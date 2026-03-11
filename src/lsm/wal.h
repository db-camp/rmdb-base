#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace lsm {

// WAL entry format:
// [total_len(4B) | type(1B: 0=PUT, 1=DELETE) | key_len(4B) | key | value_len(4B) | value]

enum class WalEntryType : uint8_t {
    PUT = 0,
    DELETE = 1,
};

class Wal {
public:
    explicit Wal(const std::string& path);
    ~Wal();

    void append_put(const std::string& key, const std::string& value);
    void append_delete(const std::string& key);
    void sync();

    // Replay all entries in the WAL.  Calls fn(type, key, value) for each.
    using ReplayFn = std::function<void(WalEntryType, const std::string&, const std::string&)>;
    static void replay(const std::string& path, const ReplayFn& fn);

    // Rotate: close current WAL and rename/delete the old file
    void close();
    static void remove_file(const std::string& path);

    const std::string& path() const { return path_; }

private:
    void write_entry(WalEntryType type, const std::string& key, const std::string& value);

    std::string path_;
    int fd_;
};

}  // namespace lsm
