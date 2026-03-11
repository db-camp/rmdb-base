#include "compaction.h"
#include "block.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

namespace lsm {

Compaction::Compaction(const std::string& db_path) : db_path_(db_path) {
    levels_.resize(kMaxLevels);
}

Compaction::~Compaction() {
    stop();
}

void Compaction::add_l0(const std::string& sstable_path) {
    std::lock_guard lock(mu_);
    levels_[0].files.insert(levels_[0].files.begin(), sstable_path);  // newest first
    save_manifest();
}

std::vector<std::pair<std::string, int>> Compaction::get_all_sstables() const {
    std::lock_guard lock(mu_);
    std::vector<std::pair<std::string, int>> result;
    for (int level = 0; level < kMaxLevels; level++) {
        for (auto& f : levels_[level].files) {
            result.push_back({f, level});
        }
    }
    return result;
}

void Compaction::start() {
    running_ = true;
    thread_ = std::thread(&Compaction::compact_loop, this);
}

void Compaction::stop() {
    running_ = false;
    cv_.notify_one();
    if (thread_.joinable()) thread_.join();
}

void Compaction::notify() {
    cv_.notify_one();
}

void Compaction::compact_loop() {
    while (running_) {
        std::unique_lock lock(mu_);
        cv_.wait_for(lock, std::chrono::seconds(5), [this] { return !running_.load(); });
        if (!running_) break;
        lock.unlock();
        maybe_compact();
    }
}

void Compaction::maybe_compact() {
    std::lock_guard lock(mu_);

    // Check L0 -> L1 trigger
    if (static_cast<int>(levels_[0].files.size()) >= kL0CompactionTrigger) {
        compact_l0_to_l1();
    }

    // Check Ln -> Ln+1
    for (int level = 1; level < kMaxLevels - 1; level++) {
        size_t level_size = 0;
        for (auto& f : levels_[level].files) {
            struct stat st;
            if (::stat(f.c_str(), &st) == 0) level_size += st.st_size;
        }
        size_t limit = kL1SizeLimit;
        for (int i = 1; i < level; i++) limit *= 10;

        if (level_size > limit) {
            compact_level(level);
        }
    }
}

void Compaction::compact_l0_to_l1() {
    // Merge all L0 files + all L1 files into new L1 files
    std::vector<std::unique_ptr<SSTableReader>> readers;

    for (auto& f : levels_[0].files) {
        auto r = SSTableReader::open(f);
        if (r) readers.push_back(std::move(r));
    }
    for (auto& f : levels_[1].files) {
        auto r = SSTableReader::open(f);
        if (r) readers.push_back(std::move(r));
    }

    if (readers.empty()) return;

    // Multi-way merge into new SSTable(s)
    struct Source {
        std::unique_ptr<SSTableReader::Iterator> iter;
        int priority;
    };
    std::vector<Source> sources;
    for (size_t i = 0; i < readers.size(); i++) {
        auto it = readers[i]->scan("", "");
        if (it && it->valid()) {
            sources.push_back({std::move(it), static_cast<int>(i)});
        }
    }

    std::vector<std::string> new_files;
    SSTableBuilder builder;
    int entries_in_builder = 0;

    auto flush_builder = [&]() {
        if (entries_in_builder == 0) return;
        std::string path = db_path_ + "/sst_" + std::to_string(next_sst_id_++) + ".sst";
        builder.finish(path);
        new_files.push_back(path);
        builder = SSTableBuilder();
        entries_in_builder = 0;
    };

    std::string last_key;
    while (true) {
        // Find source with smallest key
        int best = -1;
        for (int i = 0; i < static_cast<int>(sources.size()); i++) {
            if (!sources[i].iter->valid()) continue;
            if (best < 0 || sources[i].iter->key() < sources[best].iter->key()) {
                best = i;
            } else if (best >= 0 && sources[i].iter->key() == sources[best].iter->key()
                       && sources[i].priority < sources[best].priority) {
                best = i;
            }
        }
        if (best < 0) break;

        std::string key = sources[best].iter->key();
        auto& val = sources[best].iter->value();

        // Skip duplicates from other sources
        for (int i = 0; i < static_cast<int>(sources.size()); i++) {
            if (sources[i].iter->valid() && sources[i].iter->key() == key) {
                sources[i].iter->next();
            }
        }

        // Skip if same as last key (shouldn't happen after dedup, but safety)
        if (key == last_key && !last_key.empty()) continue;
        last_key = key;

        builder.add(key, val);
        entries_in_builder++;

        if (builder.estimated_size() >= 4 * 1024 * 1024) {  // 4MB per SST
            flush_builder();
        }
    }
    flush_builder();

    // Remove old files
    for (auto& f : levels_[0].files) ::unlink(f.c_str());
    for (auto& f : levels_[1].files) ::unlink(f.c_str());

    levels_[0].files.clear();
    levels_[1].files = std::move(new_files);
    save_manifest();
}

void Compaction::compact_level(int level) {
    if (level >= kMaxLevels - 1) return;
    int next = level + 1;

    std::vector<std::unique_ptr<SSTableReader>> readers;
    for (auto& f : levels_[level].files) {
        auto r = SSTableReader::open(f);
        if (r) readers.push_back(std::move(r));
    }
    for (auto& f : levels_[next].files) {
        auto r = SSTableReader::open(f);
        if (r) readers.push_back(std::move(r));
    }

    if (readers.empty()) return;

    struct Source {
        std::unique_ptr<SSTableReader::Iterator> iter;
        int priority;
    };
    std::vector<Source> sources;
    for (size_t i = 0; i < readers.size(); i++) {
        auto it = readers[i]->scan("", "");
        if (it && it->valid()) {
            sources.push_back({std::move(it), static_cast<int>(i)});
        }
    }

    std::vector<std::string> new_files;
    SSTableBuilder builder;
    int entries_in_builder = 0;

    auto flush_builder = [&]() {
        if (entries_in_builder == 0) return;
        std::string path = db_path_ + "/sst_" + std::to_string(next_sst_id_++) + ".sst";
        builder.finish(path);
        new_files.push_back(path);
        builder = SSTableBuilder();
        entries_in_builder = 0;
    };

    std::string last_key;
    while (true) {
        int best = -1;
        for (int i = 0; i < static_cast<int>(sources.size()); i++) {
            if (!sources[i].iter->valid()) continue;
            if (best < 0 || sources[i].iter->key() < sources[best].iter->key()) {
                best = i;
            } else if (best >= 0 && sources[i].iter->key() == sources[best].iter->key()
                       && sources[i].priority < sources[best].priority) {
                best = i;
            }
        }
        if (best < 0) break;

        std::string key = sources[best].iter->key();
        auto& val = sources[best].iter->value();

        for (int i = 0; i < static_cast<int>(sources.size()); i++) {
            if (sources[i].iter->valid() && sources[i].iter->key() == key) {
                sources[i].iter->next();
            }
        }

        if (key == last_key && !last_key.empty()) continue;
        last_key = key;

        builder.add(key, val);
        entries_in_builder++;

        if (builder.estimated_size() >= 4 * 1024 * 1024) {
            flush_builder();
        }
    }
    flush_builder();

    for (auto& f : levels_[level].files) ::unlink(f.c_str());
    for (auto& f : levels_[next].files) ::unlink(f.c_str());

    levels_[level].files.clear();
    levels_[next].files = std::move(new_files);
    save_manifest();
}

void Compaction::load_manifest() {
    std::string path = db_path_ + "/MANIFEST";
    std::ifstream ifs(path);
    if (!ifs.is_open()) return;

    levels_.clear();
    levels_.resize(kMaxLevels);

    int max_id = 0;
    std::string line;
    while (std::getline(ifs, line)) {
        std::istringstream iss(line);
        int level;
        std::string file;
        if (iss >> level >> file) {
            if (level >= 0 && level < kMaxLevels) {
                levels_[level].files.push_back(file);
            }
            // Extract sst id to maintain next_sst_id_
            auto pos = file.find("sst_");
            if (pos != std::string::npos) {
                auto end = file.find(".sst", pos);
                if (end != std::string::npos) {
                    int id = std::stoi(file.substr(pos + 4, end - pos - 4));
                    if (id >= max_id) max_id = id + 1;
                }
            }
        }
    }
    next_sst_id_ = max_id;
}

void Compaction::save_manifest() const {
    std::string path = db_path_ + "/MANIFEST";
    std::ofstream ofs(path, std::ios::trunc);
    for (int level = 0; level < kMaxLevels; level++) {
        for (auto& f : levels_[level].files) {
            ofs << level << " " << f << "\n";
        }
    }
    ofs.flush();
}

}  // namespace lsm
