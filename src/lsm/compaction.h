#pragma once

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "sstable.h"

namespace lsm {

// Manifest tracks which SSTables belong to which level.
// Persisted as a simple text file: each line is "level filepath"
struct LevelMeta {
    std::vector<std::string> files;  // SSTable file paths
};

class Compaction {
public:
    explicit Compaction(const std::string& db_path);
    ~Compaction();

    // Add an L0 SSTable (just flushed from MemTable)
    void add_l0(const std::string& sstable_path);

    // Get all SSTables in order (L0 newest first, then L1, L2, ...)
    // Returns pairs of (path, level)
    std::vector<std::pair<std::string, int>> get_all_sstables() const;

    // Start/stop background compaction thread
    void start();
    void stop();

    // Force a compaction check (used after flush)
    void notify();

    // Load manifest from disk
    void load_manifest();
    void save_manifest() const;

    int next_sst_id() { return next_sst_id_++; }

private:
    void compact_loop();
    void maybe_compact();
    void compact_l0_to_l1();
    void compact_level(int level);

    std::string db_path_;
    std::vector<LevelMeta> levels_;  // levels_[0] = L0, etc.
    mutable std::mutex mu_;
    std::condition_variable cv_;
    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<int> next_sst_id_{0};

    static constexpr int kL0CompactionTrigger = 4;
    static constexpr int kMaxLevels = 7;
    static constexpr size_t kL1SizeLimit = 10 * 1024 * 1024;  // 10MB
};

}  // namespace lsm
