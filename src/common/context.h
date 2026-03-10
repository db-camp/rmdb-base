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

#include "transaction/transaction.h"
#include "transaction/concurrency/lock_manager.h"
#include "recovery/log_manager.h"
#include "common/config.h"

#include <cstring>

class OutputWriter;

class ResponseBuffer {
public:
    char* data;
    int* offset;
    bool ellipsis = false;

    ResponseBuffer(char* data_, int* offset_) : data(data_), offset(offset_) {}

    void append(const char* src, size_t len) {
        if (!ellipsis && *offset + static_cast<int>(len) < BUFFER_LENGTH) {
            memcpy(data + *offset, src, len);
            *offset += len;
        } else {
            ellipsis = true;
        }
    }
};

// used for data_send
static int const_offset = -1;

class Context {
public:
    Context (LockManager *lock_mgr, LogManager *log_mgr,
            Transaction *txn, char *data_send = nullptr, int *offset = &const_offset)
        : lock_mgr_(lock_mgr), log_mgr_(log_mgr), txn_(txn),
          data_send_(data_send), offset_(offset) {
            ellipsis_ = false;
            if (data_send && offset) {
                response_ = new ResponseBuffer(data_send, offset);
            }
          }

    ~Context() {
        delete response_;
    }

    // TransactionManager *txn_mgr_;
    LockManager *lock_mgr_;
    LogManager *log_mgr_;
    Transaction *txn_;
    char *data_send_;
    int *offset_;
    bool ellipsis_;
    OutputWriter *output_ = nullptr;
    ResponseBuffer *response_ = nullptr;
};