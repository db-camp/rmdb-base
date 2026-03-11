#include "wal.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstring>
#include <functional>
#include <stdexcept>
#include <vector>

namespace lsm {

Wal::Wal(const std::string& path) : path_(path) {
    fd_ = ::open(path.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd_ < 0) {
        throw std::runtime_error("Failed to open WAL file: " + path);
    }
}

Wal::~Wal() {
    if (fd_ >= 0) ::close(fd_);
}

void Wal::write_entry(WalEntryType type, const std::string& key, const std::string& value) {
    uint32_t key_len = static_cast<uint32_t>(key.size());
    uint32_t val_len = static_cast<uint32_t>(value.size());
    uint32_t total_len = 4 + 1 + 4 + key_len + 4 + val_len;

    std::vector<char> buf(total_len);
    char* p = buf.data();

    std::memcpy(p, &total_len, 4); p += 4;
    *p = static_cast<char>(type); p += 1;
    std::memcpy(p, &key_len, 4); p += 4;
    std::memcpy(p, key.data(), key_len); p += key_len;
    std::memcpy(p, &val_len, 4); p += 4;
    std::memcpy(p, value.data(), val_len);

    ssize_t written = ::write(fd_, buf.data(), total_len);
    if (written != static_cast<ssize_t>(total_len)) {
        throw std::runtime_error("WAL write failed");
    }
}

void Wal::append_put(const std::string& key, const std::string& value) {
    write_entry(WalEntryType::PUT, key, value);
}

void Wal::append_delete(const std::string& key) {
    write_entry(WalEntryType::DELETE, key, "");
}

void Wal::sync() {
    if (fd_ >= 0) ::fsync(fd_);
}

void Wal::close() {
    if (fd_ >= 0) {
        ::fsync(fd_);
        ::close(fd_);
        fd_ = -1;
    }
}

void Wal::remove_file(const std::string& path) {
    ::unlink(path.c_str());
}

void Wal::replay(const std::string& path, const ReplayFn& fn) {
    int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) return;  // no WAL file = nothing to replay

    // Read entire file
    struct stat st;
    if (::fstat(fd, &st) != 0 || st.st_size == 0) {
        ::close(fd);
        return;
    }

    std::vector<char> data(st.st_size);
    ssize_t rd = ::read(fd, data.data(), st.st_size);
    ::close(fd);
    if (rd != st.st_size) return;

    size_t offset = 0;
    while (offset + 13 <= static_cast<size_t>(rd)) {  // min entry: 4+1+4+0+4+0 = 13
        uint32_t total_len;
        std::memcpy(&total_len, data.data() + offset, 4);
        if (offset + total_len > static_cast<size_t>(rd)) break;

        const char* p = data.data() + offset + 4;
        WalEntryType type = static_cast<WalEntryType>(*p); p += 1;

        uint32_t key_len;
        std::memcpy(&key_len, p, 4); p += 4;
        std::string key(p, key_len); p += key_len;

        uint32_t val_len;
        std::memcpy(&val_len, p, 4); p += 4;
        std::string value(p, val_len);

        fn(type, key, value);
        offset += total_len;
    }
}

}  // namespace lsm
