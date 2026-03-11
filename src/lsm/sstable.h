#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace lsm {

// SSTable file format:
// [Data Block 0] [Data Block 1] ... [Data Block N]
// [Index Block: per data block: first_key_len(4B) | first_key | block_offset(8B) | block_size(4B)]
// [Footer: index_offset(8B) | num_blocks(4B) | magic(4B) = 0x52534D44]

static constexpr uint32_t kSSTableMagic = 0x52534D44;  // "RSMD"
static constexpr size_t kDefaultBlockSize = 4096;

struct SSTableIndexEntry {
    std::string first_key;
    uint64_t block_offset;
    uint32_t block_size;
};

class SSTableBuilder {
public:
    explicit SSTableBuilder(size_t target_block_size = kDefaultBlockSize);

    void add(const std::string& key, const std::optional<std::string>& value);
    void finish(const std::string& path);
    size_t estimated_size() const { return data_buf_.size(); }

private:
    void flush_block();

    size_t target_block_size_;
    std::string data_buf_;       // accumulated data blocks
    std::string cur_block_;      // current block being built
    std::string cur_first_key_;  // first key of current block
    size_t cur_block_entries_;
    std::vector<SSTableIndexEntry> index_;
};

class SSTableReader {
public:
    static std::unique_ptr<SSTableReader> open(const std::string& path);

    struct Iterator {
        virtual ~Iterator() = default;
        virtual bool valid() const = 0;
        virtual const std::string& key() const = 0;
        virtual const std::optional<std::string>& value() const = 0;
        virtual void next() = 0;
    };

    std::optional<std::optional<std::string>> get(const std::string& key) const;
    std::unique_ptr<Iterator> scan(const std::string& start, const std::string& end) const;

    const std::string& path() const { return path_; }
    const std::string& min_key() const { return index_.front().first_key; }
    const std::string& max_key() const { return max_key_; }

private:
    SSTableReader() = default;

    std::string path_;
    std::string data_;  // mmap'd or read into memory
    std::vector<SSTableIndexEntry> index_;
    std::string max_key_;

    int find_block(const std::string& key) const;

    class ScanIterator : public Iterator {
    public:
        ScanIterator(const SSTableReader* reader, int block_idx, const std::string& start, std::string end);
        bool valid() const override;
        const std::string& key() const override { return cur_key_; }
        const std::optional<std::string>& value() const override { return cur_value_; }
        void next() override;

    private:
        void advance_to_valid();
        void load_block(int idx);

        const SSTableReader* reader_;
        std::string end_;
        int cur_block_;
        size_t block_pos_;
        size_t block_end_;
        std::string cur_key_;
        std::optional<std::string> cur_value_;
        bool valid_;
    };
};

}  // namespace lsm
