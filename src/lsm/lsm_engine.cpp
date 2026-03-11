#include "lsm_engine.h"
#include "compaction.h"
#include "memtable.h"
#include "sstable.h"
#include "wal.h"

#include <sys/stat.h>
#include <algorithm>

namespace lsm {

// Adapter: wraps a MemTable::Iterator as an IterSource
class MemTableSource : public IterSource {
public:
    explicit MemTableSource(std::unique_ptr<MemTable::Iterator> it) : it_(std::move(it)) {}
    bool valid() const override { return it_->valid(); }
    const std::string& key() const override { return it_->key(); }
    const std::optional<std::string>& value() const override { return it_->value(); }
    void next() override { it_->next(); }
private:
    std::unique_ptr<MemTable::Iterator> it_;
};

// Adapter: wraps an SSTableReader::Iterator as an IterSource
class SSTableSource : public IterSource {
public:
    explicit SSTableSource(std::unique_ptr<SSTableReader::Iterator> it) : it_(std::move(it)) {}
    bool valid() const override { return it_->valid(); }
    const std::string& key() const override { return it_->key(); }
    const std::optional<std::string>& value() const override { return it_->value(); }
    void next() override { it_->next(); }
private:
    std::unique_ptr<SSTableReader::Iterator> it_;
};

LsmEngine::LsmEngine(const std::string& db_path)
    : db_path_(db_path), shutdown_(false) {
    // Ensure directory exists
    struct stat st;
    if (::stat(db_path.c_str(), &st) != 0) {
        ::mkdir(db_path.c_str(), 0755);
    }

    compaction_ = std::make_unique<Compaction>(db_path);
    compaction_->load_manifest();

    memtable_ = std::make_unique<MemTable>();

    // Recover from WAL if it exists
    recover();

    wal_ = std::make_unique<Wal>(db_path + "/wal.log");

    compaction_->start();
}

LsmEngine::~LsmEngine() {
    if (!shutdown_) shutdown();
}

void LsmEngine::recover() {
    std::string wal_path = db_path_ + "/wal.log";
    Wal::replay(wal_path, [this](WalEntryType type, const std::string& key, const std::string& value) {
        if (type == WalEntryType::PUT) {
            memtable_->put(key, value);
        } else {
            memtable_->remove(key);
        }
    });
}

void LsmEngine::put(const std::string& key, const std::string& value) {
    wal_->append_put(key, value);
    memtable_->put(key, value);
    maybe_flush();
}

std::optional<std::string> LsmEngine::get(const std::string& key) {
    // Check active memtable
    auto result = memtable_->get(key);
    if (result.has_value()) {
        return *result;  // could be nullopt (tombstone) or a value
    }

    // Check immutable memtable
    if (imm_memtable_) {
        result = imm_memtable_->get(key);
        if (result.has_value()) {
            return *result;
        }
    }

    // Check SSTables (newest first)
    auto sstables = open_sstables();
    for (auto& sst : sstables) {
        auto r = sst->get(key);
        if (r.has_value()) {
            return *r;  // could be tombstone (nullopt) or value
        }
    }

    return std::nullopt;
}

void LsmEngine::remove(const std::string& key) {
    wal_->append_delete(key);
    memtable_->remove(key);
    maybe_flush();
}

std::unique_ptr<LsmIterator> LsmEngine::scan(const std::string& start, const std::string& end) {
    std::vector<std::unique_ptr<IterSource>> sources;

    // Source 0: active memtable (newest)
    sources.push_back(std::make_unique<MemTableSource>(memtable_->scan(start, end)));

    // Source 1: immutable memtable
    if (imm_memtable_) {
        sources.push_back(std::make_unique<MemTableSource>(imm_memtable_->scan(start, end)));
    }

    // Sources 2+: SSTables
    auto sstables = open_sstables();
    for (auto& sst : sstables) {
        sources.push_back(std::make_unique<SSTableSource>(sst->scan(start, end)));
    }

    return std::make_unique<MergeIterator>(std::move(sources));
}

void LsmEngine::remove_prefix(const std::string& prefix, const std::string& prefix_end) {
    // Scan all keys with this prefix and tombstone them
    auto iter = scan(prefix, prefix_end);
    while (iter && iter->valid()) {
        std::string key = iter->key();
        iter->next();
        // Write tombstone
        wal_->append_delete(key);
        memtable_->remove(key);
    }
    maybe_flush();
}

void LsmEngine::maybe_flush() {
    if (memtable_->approximate_size() >= kMemTableFlushSize) {
        do_flush();
    }
}

void LsmEngine::do_flush() {
    if (memtable_->empty()) return;

    // Swap memtable to immutable
    imm_memtable_ = std::move(memtable_);
    memtable_ = std::make_unique<MemTable>();

    // Rotate WAL
    wal_->close();
    std::string old_wal = db_path_ + "/wal.log";
    std::string imm_wal = db_path_ + "/wal_imm.log";
    ::rename(old_wal.c_str(), imm_wal.c_str());
    wal_ = std::make_unique<Wal>(old_wal);

    // Build SSTable from immutable memtable
    SSTableBuilder builder;
    imm_memtable_->for_each([&](const std::string& key, const std::optional<std::string>& value) {
        builder.add(key, value);
    });

    std::string sst_path = db_path_ + "/sst_" + std::to_string(compaction_->next_sst_id()) + ".sst";
    builder.finish(sst_path);

    compaction_->add_l0(sst_path);
    compaction_->notify();

    // Clear immutable memtable and remove immutable WAL
    imm_memtable_.reset();
    Wal::remove_file(imm_wal);
}

void LsmEngine::flush() {
    do_flush();
}

void LsmEngine::shutdown() {
    if (shutdown_) return;
    shutdown_ = true;

    // Flush remaining memtable
    do_flush();

    compaction_->stop();

    if (wal_) {
        wal_->close();
    }
}

std::vector<std::unique_ptr<SSTableReader>> LsmEngine::open_sstables() const {
    auto all = compaction_->get_all_sstables();
    std::vector<std::unique_ptr<SSTableReader>> readers;
    for (auto& [path, level] : all) {
        auto r = SSTableReader::open(path);
        if (r) readers.push_back(std::move(r));
    }
    return readers;
}

}  // namespace lsm
