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

#include <atomic>
#include <memory>

#include "common/context.h"
#include "rm_defs.h"
#include "lsm/lsm_engine.h"
#include "lsm/key_encoding.h"

class RmManager;

class RmFileHandle {
    friend class RmScan;
    friend class RmManager;

public:
    RmFileHandle(lsm::LsmEngine* engine, int table_id, int record_size, int64_t start_row_id)
        : engine_(engine), table_id_(table_id), record_size_(record_size),
          next_row_id_(start_row_id) {}

    RmFileHdr get_file_hdr() {
        RmFileHdr hdr{};
        hdr.record_size = record_size_;
        return hdr;
    }

    int GetFd() { return table_id_; }
    int get_table_id() const { return table_id_; }
    int get_record_size() const { return record_size_; }
    int64_t get_next_row_id() const { return next_row_id_.load(); }

    bool is_record(const Rid& rid) const {
        auto key = lsm::encode_record_key(table_id_, rid.row_id);
        return engine_->get(key).has_value();
    }

    std::unique_ptr<RmRecord> get_record(const Rid& rid, Context* context) const;
    Rid insert_record(char* buf, Context* context);
    void insert_record(const Rid& rid, char* buf);
    void delete_record(const Rid& rid, Context* context);
    void update_record(const Rid& rid, char* buf, Context* context);

private:
    lsm::LsmEngine* engine_;
    int table_id_;
    int record_size_;
    std::atomic<int64_t> next_row_id_;
};
