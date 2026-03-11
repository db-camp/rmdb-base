#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace lsm {

// Data block: sequence of entries, each:
//   [key_len(4B) | key | value_len(4B) | value]
// Tombstones: value_len = 0xFFFFFFFF

static constexpr uint32_t kTombstoneMarker = 0xFFFFFFFF;

struct BlockEntry {
    std::string key;
    std::optional<std::string> value;  // nullopt = tombstone
};

// Reads entries from a raw data block
class BlockReader {
public:
    BlockReader(const char* data, size_t size);

    bool valid() const { return pos_ < size_; }
    BlockEntry read_entry();

private:
    const char* data_;
    size_t size_;
    size_t pos_;
};

// Builds a data block incrementally
class BlockBuilder {
public:
    void add(const std::string& key, const std::optional<std::string>& value);
    size_t estimated_size() const { return buf_.size(); }
    std::string finish();
    void reset();

private:
    std::string buf_;
};

}  // namespace lsm
