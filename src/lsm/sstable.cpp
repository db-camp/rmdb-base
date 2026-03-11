#include "sstable.h"
#include "block.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace lsm {

// ─── SSTableBuilder ────────────────────────────────────────────────────

SSTableBuilder::SSTableBuilder(size_t target_block_size)
    : target_block_size_(target_block_size), cur_block_entries_(0) {}

void SSTableBuilder::add(const std::string& key, const std::optional<std::string>& value) {
    if (cur_block_entries_ == 0) {
        cur_first_key_ = key;
    }

    BlockBuilder bb;
    bb.add(key, value);
    std::string entry_data = bb.finish();
    cur_block_.append(entry_data);
    cur_block_entries_++;

    if (cur_block_.size() >= target_block_size_) {
        flush_block();
    }
}

void SSTableBuilder::flush_block() {
    if (cur_block_entries_ == 0) return;

    SSTableIndexEntry idx;
    idx.first_key = cur_first_key_;
    idx.block_offset = data_buf_.size();
    idx.block_size = static_cast<uint32_t>(cur_block_.size());
    index_.push_back(std::move(idx));

    data_buf_.append(cur_block_);
    cur_block_.clear();
    cur_block_entries_ = 0;
}

void SSTableBuilder::finish(const std::string& path) {
    flush_block();  // flush any remaining block

    // Build index block
    std::string index_buf;
    for (auto& entry : index_) {
        uint32_t key_len = static_cast<uint32_t>(entry.first_key.size());
        index_buf.append(reinterpret_cast<const char*>(&key_len), 4);
        index_buf.append(entry.first_key);
        index_buf.append(reinterpret_cast<const char*>(&entry.block_offset), 8);
        index_buf.append(reinterpret_cast<const char*>(&entry.block_size), 4);
    }

    uint64_t index_offset = data_buf_.size();
    data_buf_.append(index_buf);

    // Footer
    uint32_t num_blocks = static_cast<uint32_t>(index_.size());
    uint32_t magic = kSSTableMagic;
    data_buf_.append(reinterpret_cast<const char*>(&index_offset), 8);
    data_buf_.append(reinterpret_cast<const char*>(&num_blocks), 4);
    data_buf_.append(reinterpret_cast<const char*>(&magic), 4);

    // Write to file
    int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) throw std::runtime_error("Cannot create SSTable: " + path);

    size_t written = 0;
    while (written < data_buf_.size()) {
        ssize_t w = ::write(fd, data_buf_.data() + written, data_buf_.size() - written);
        if (w <= 0) {
            ::close(fd);
            throw std::runtime_error("SSTable write failed");
        }
        written += w;
    }
    ::fsync(fd);
    ::close(fd);
}

// ─── SSTableReader ─────────────────────────────────────────────────────

std::unique_ptr<SSTableReader> SSTableReader::open(const std::string& path) {
    int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) return nullptr;

    struct stat st;
    if (::fstat(fd, &st) != 0 || st.st_size < 16) {
        ::close(fd);
        return nullptr;
    }

    auto reader = std::unique_ptr<SSTableReader>(new SSTableReader());
    reader->path_ = path;
    reader->data_.resize(st.st_size);

    ssize_t rd = ::read(fd, reader->data_.data(), st.st_size);
    ::close(fd);
    if (rd != st.st_size) return nullptr;

    const char* base = reader->data_.data();
    size_t file_size = static_cast<size_t>(st.st_size);

    // Read footer (last 16 bytes)
    const char* footer = base + file_size - 16;
    uint64_t index_offset;
    uint32_t num_blocks, magic;
    std::memcpy(&index_offset, footer, 8);
    std::memcpy(&num_blocks, footer + 8, 4);
    std::memcpy(&magic, footer + 12, 4);

    if (magic != kSSTableMagic) return nullptr;

    // Parse index
    const char* ip = base + index_offset;
    for (uint32_t i = 0; i < num_blocks; i++) {
        SSTableIndexEntry entry;
        uint32_t key_len;
        std::memcpy(&key_len, ip, 4); ip += 4;
        entry.first_key.assign(ip, key_len); ip += key_len;
        std::memcpy(&entry.block_offset, ip, 8); ip += 8;
        std::memcpy(&entry.block_size, ip, 4); ip += 4;
        reader->index_.push_back(std::move(entry));
    }

    // Find max key by scanning last block
    if (!reader->index_.empty()) {
        auto& last = reader->index_.back();
        BlockReader br(base + last.block_offset, last.block_size);
        while (br.valid()) {
            auto e = br.read_entry();
            reader->max_key_ = std::move(e.key);
        }
    }

    return reader;
}

int SSTableReader::find_block(const std::string& key) const {
    // Binary search: find the last block whose first_key <= key
    int lo = 0, hi = static_cast<int>(index_.size()) - 1;
    int result = -1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        if (index_[mid].first_key <= key) {
            result = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return result;
}

std::optional<std::optional<std::string>> SSTableReader::get(const std::string& key) const {
    int block_idx = find_block(key);
    if (block_idx < 0) return std::nullopt;

    auto& idx = index_[block_idx];
    BlockReader br(data_.data() + idx.block_offset, idx.block_size);
    while (br.valid()) {
        auto entry = br.read_entry();
        if (entry.key == key) {
            return entry.value;  // found (could be tombstone)
        }
        if (entry.key > key) break;
    }
    return std::nullopt;  // not found
}

std::unique_ptr<SSTableReader::Iterator> SSTableReader::scan(
    const std::string& start, const std::string& end) const {
    int block_idx = find_block(start);
    if (block_idx < 0) block_idx = 0;
    return std::make_unique<ScanIterator>(this, block_idx, start, end);
}

// ─── ScanIterator ──────────────────────────────────────────────────────

SSTableReader::ScanIterator::ScanIterator(
    const SSTableReader* reader, int block_idx, const std::string& start, std::string end)
    : reader_(reader), end_(std::move(end)), cur_block_(block_idx),
      block_pos_(0), block_end_(0), valid_(false) {
    if (cur_block_ < 0 || cur_block_ >= static_cast<int>(reader_->index_.size())) {
        valid_ = false;
        return;
    }
    load_block(cur_block_);
    // Skip entries before start
    while (valid_ && cur_key_ < start) {
        next();
    }
}

void SSTableReader::ScanIterator::load_block(int idx) {
    if (idx < 0 || idx >= static_cast<int>(reader_->index_.size())) {
        valid_ = false;
        return;
    }
    cur_block_ = idx;
    auto& entry = reader_->index_[idx];
    block_pos_ = entry.block_offset;
    block_end_ = entry.block_offset + entry.block_size;
    advance_to_valid();
}

void SSTableReader::ScanIterator::advance_to_valid() {
    if (block_pos_ >= block_end_) {
        valid_ = false;
        return;
    }

    const char* data = reader_->data_.data();
    // Read one entry
    if (block_pos_ + 4 > block_end_) { valid_ = false; return; }
    uint32_t key_len;
    std::memcpy(&key_len, data + block_pos_, 4);
    block_pos_ += 4;

    if (block_pos_ + key_len > block_end_) { valid_ = false; return; }
    cur_key_.assign(data + block_pos_, key_len);
    block_pos_ += key_len;

    if (block_pos_ + 4 > block_end_) { valid_ = false; return; }
    uint32_t val_len;
    std::memcpy(&val_len, data + block_pos_, 4);
    block_pos_ += 4;

    if (val_len == kTombstoneMarker) {
        cur_value_ = std::nullopt;
    } else {
        if (block_pos_ + val_len > block_end_) { valid_ = false; return; }
        cur_value_ = std::string(data + block_pos_, val_len);
        block_pos_ += val_len;
    }

    // Check end bound
    if (!end_.empty() && cur_key_ >= end_) {
        valid_ = false;
        return;
    }
    valid_ = true;
}

bool SSTableReader::ScanIterator::valid() const {
    return valid_;
}

void SSTableReader::ScanIterator::next() {
    if (!valid_) return;

    if (block_pos_ < block_end_) {
        advance_to_valid();
    } else {
        // Move to next block
        load_block(cur_block_ + 1);
    }
}

}  // namespace lsm
