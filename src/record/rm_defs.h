/* Copyright (c) 2023 Renmin University of China
RMDB is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
        http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#pragma once

#include "defs.h"
#include "common/config.h"
#include "errors.h"

#include <vector>
#include <cstring>

constexpr int RM_MAX_RECORD_SIZE = 512;

struct TupleMeta {
    timestamp_t ts_;
    bool is_deleted_;

    friend auto operator==(const TupleMeta &a, const TupleMeta &b) {
        return a.ts_ == b.ts_ && a.is_deleted_ == b.is_deleted_;
    }

    friend auto operator!=(const TupleMeta &a, const TupleMeta &b) { return !(a == b); }
};

/* Kept for interface compatibility; most fields are informational in LSM mode */
struct RmFileHdr {
    int record_size;
    int num_pages;              // unused in LSM mode
    int num_records_per_page;   // unused in LSM mode
    int first_free_page_no;     // unused in LSM mode
    int bitmap_size;            // unused in LSM mode
};

/* 表中的记录 */
struct RmRecord {
    char* data;  // 记录的数据（指向 buf_ 内部）
    int size;    // 记录的大小

    RmRecord() : data(nullptr), size(0) {}

    RmRecord(const RmRecord& other) : size(other.size), buf_(other.size) {
        if (other.data) {
            memcpy(buf_.data(), other.data, size);
        }
        data = buf_.data();
    }

    RmRecord &operator=(const RmRecord& other) {
        if (this != &other) {
            size = other.size;
            buf_.resize(size);
            if (other.data) {
                memcpy(buf_.data(), other.data, size);
            }
            data = buf_.data();
        }
        return *this;
    }

    RmRecord(int size_) : size(size_), buf_(size_) {
        data = buf_.data();
    }

    RmRecord(int size_, char* data_) : size(size_), buf_(size_) {
        memcpy(buf_.data(), data_, size_);
        data = buf_.data();
    }

    void SetData(char* data_) {
        memcpy(data, data_, size);
    }

    void Deserialize(const char* data_) {
        size = *reinterpret_cast<const int*>(data_);
        buf_.resize(size);
        memcpy(buf_.data(), data_ + sizeof(int), size);
        data = buf_.data();
    }

    ~RmRecord() = default;

private:
    std::vector<char> buf_;
};
