#include "block.h"

#include <cstring>
#include <stdexcept>

namespace lsm {

BlockReader::BlockReader(const char* data, size_t size)
    : data_(data), size_(size), pos_(0) {}

BlockEntry BlockReader::read_entry() {
    BlockEntry entry;
    if (pos_ + 4 > size_) throw std::runtime_error("block read: truncated key_len");

    uint32_t key_len;
    std::memcpy(&key_len, data_ + pos_, 4);
    pos_ += 4;

    if (pos_ + key_len > size_) throw std::runtime_error("block read: truncated key");
    entry.key.assign(data_ + pos_, key_len);
    pos_ += key_len;

    if (pos_ + 4 > size_) throw std::runtime_error("block read: truncated value_len");
    uint32_t val_len;
    std::memcpy(&val_len, data_ + pos_, 4);
    pos_ += 4;

    if (val_len == kTombstoneMarker) {
        entry.value = std::nullopt;
    } else {
        if (pos_ + val_len > size_) throw std::runtime_error("block read: truncated value");
        entry.value = std::string(data_ + pos_, val_len);
        pos_ += val_len;
    }
    return entry;
}

void BlockBuilder::add(const std::string& key, const std::optional<std::string>& value) {
    uint32_t key_len = static_cast<uint32_t>(key.size());
    buf_.append(reinterpret_cast<const char*>(&key_len), 4);
    buf_.append(key);

    if (value.has_value()) {
        uint32_t val_len = static_cast<uint32_t>(value->size());
        buf_.append(reinterpret_cast<const char*>(&val_len), 4);
        buf_.append(*value);
    } else {
        uint32_t marker = kTombstoneMarker;
        buf_.append(reinterpret_cast<const char*>(&marker), 4);
    }
}

std::string BlockBuilder::finish() {
    return std::move(buf_);
}

void BlockBuilder::reset() {
    buf_.clear();
}

}  // namespace lsm
