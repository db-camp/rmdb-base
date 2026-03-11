#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include "defs.h"

namespace lsm {

// Big-endian encoding so byte comparison = logical comparison.

inline void encode_be32(char* buf, uint32_t val) {
    buf[0] = static_cast<char>((val >> 24) & 0xFF);
    buf[1] = static_cast<char>((val >> 16) & 0xFF);
    buf[2] = static_cast<char>((val >> 8) & 0xFF);
    buf[3] = static_cast<char>(val & 0xFF);
}

inline uint32_t decode_be32(const char* buf) {
    return (static_cast<uint32_t>(static_cast<uint8_t>(buf[0])) << 24) |
           (static_cast<uint32_t>(static_cast<uint8_t>(buf[1])) << 16) |
           (static_cast<uint32_t>(static_cast<uint8_t>(buf[2])) << 8) |
           static_cast<uint32_t>(static_cast<uint8_t>(buf[3]));
}

inline void encode_be64(char* buf, uint64_t val) {
    buf[0] = static_cast<char>((val >> 56) & 0xFF);
    buf[1] = static_cast<char>((val >> 48) & 0xFF);
    buf[2] = static_cast<char>((val >> 40) & 0xFF);
    buf[3] = static_cast<char>((val >> 32) & 0xFF);
    buf[4] = static_cast<char>((val >> 24) & 0xFF);
    buf[5] = static_cast<char>((val >> 16) & 0xFF);
    buf[6] = static_cast<char>((val >> 8) & 0xFF);
    buf[7] = static_cast<char>(val & 0xFF);
}

inline uint64_t decode_be64(const char* buf) {
    return (static_cast<uint64_t>(static_cast<uint8_t>(buf[0])) << 56) |
           (static_cast<uint64_t>(static_cast<uint8_t>(buf[1])) << 48) |
           (static_cast<uint64_t>(static_cast<uint8_t>(buf[2])) << 40) |
           (static_cast<uint64_t>(static_cast<uint8_t>(buf[3])) << 32) |
           (static_cast<uint64_t>(static_cast<uint8_t>(buf[4])) << 24) |
           (static_cast<uint64_t>(static_cast<uint8_t>(buf[5])) << 16) |
           (static_cast<uint64_t>(static_cast<uint8_t>(buf[6])) << 8) |
           static_cast<uint64_t>(static_cast<uint8_t>(buf[7]));
}

// Record key: [table_id(4B BE) | row_id(8B BE)]  -> value = serialized row
inline std::string encode_record_key(int table_id, int64_t row_id) {
    char buf[12];
    encode_be32(buf, static_cast<uint32_t>(table_id));
    encode_be64(buf + 4, static_cast<uint64_t>(row_id));
    return std::string(buf, 12);
}

inline std::pair<int, int64_t> decode_record_key(const std::string& key) {
    int table_id = static_cast<int>(decode_be32(key.data()));
    int64_t row_id = static_cast<int64_t>(decode_be64(key.data() + 4));
    return {table_id, row_id};
}

inline std::string record_key_prefix(int table_id) {
    char buf[4];
    encode_be32(buf, static_cast<uint32_t>(table_id));
    return std::string(buf, 4);
}

// Record key end: prefix for table_id+1 (exclusive upper bound)
inline std::string record_key_prefix_end(int table_id) {
    char buf[4];
    encode_be32(buf, static_cast<uint32_t>(table_id + 1));
    return std::string(buf, 4);
}

// Index key: [index_id(4B BE) | col_values(var) | row_id(8B BE)] -> value = empty
inline std::string encode_index_key(int index_id, const char* cols, int col_len, int64_t row_id) {
    std::string key(4 + col_len + 8, '\0');
    encode_be32(&key[0], static_cast<uint32_t>(index_id));
    std::memcpy(&key[4], cols, col_len);
    encode_be64(&key[4 + col_len], static_cast<uint64_t>(row_id));
    return key;
}

// Decode row_id from the last 8 bytes of an index key
inline Rid decode_rid_from_index_key(const std::string& key, int col_len) {
    int64_t row_id = static_cast<int64_t>(decode_be64(key.data() + 4 + col_len));
    return Rid{row_id};
}

inline std::string index_key_prefix(int index_id) {
    char buf[4];
    encode_be32(buf, static_cast<uint32_t>(index_id));
    return std::string(buf, 4);
}

inline std::string index_key_prefix_end(int index_id) {
    char buf[4];
    encode_be32(buf, static_cast<uint32_t>(index_id + 1));
    return std::string(buf, 4);
}

// Encode index key prefix (index_id + col_values, no row_id) for range scans
inline std::string encode_index_key_prefix(int index_id, const char* cols, int col_len) {
    std::string key(4 + col_len, '\0');
    encode_be32(&key[0], static_cast<uint32_t>(index_id));
    std::memcpy(&key[4], cols, col_len);
    return key;
}

}  // namespace lsm
