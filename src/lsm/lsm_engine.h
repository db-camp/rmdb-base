#pragma once

#include <memory>
#include <optional>
#include <string>

#include "lsm_iterator.h"

namespace lsm {

class MemTable;
class Wal;
class Compaction;
class SSTableReader;

class LsmEngine {
public:
    explicit LsmEngine(const std::string& db_path);
    ~LsmEngine();

    void put(const std::string& key, const std::string& value);
    std::optional<std::string> get(const std::string& key);
    void remove(const std::string& key);
    std::unique_ptr<LsmIterator> scan(const std::string& start, const std::string& end);

    // Range delete: removes all keys with the given prefix
    void remove_prefix(const std::string& prefix, const std::string& prefix_end);

    void flush();       // force MemTable -> SSTable
    void shutdown();    // flush + stop compaction thread

    static constexpr size_t kMemTableFlushSize = 4 * 1024 * 1024;  // 4MB

private:
    void maybe_flush();
    void do_flush();
    void recover();
    std::vector<std::unique_ptr<SSTableReader>> open_sstables() const;

    std::string db_path_;
    std::unique_ptr<MemTable> memtable_;
    std::unique_ptr<MemTable> imm_memtable_;  // immutable, being flushed
    std::unique_ptr<Wal> wal_;
    std::unique_ptr<Compaction> compaction_;
    bool shutdown_;
};

}  // namespace lsm
