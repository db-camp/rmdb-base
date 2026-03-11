/* Copyright (c) 2023 Renmin University of China
RMDB is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
        http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include "rm_file_handle.h"

#include <algorithm>
#include <cstring>

std::unique_ptr<RmRecord> RmFileHandle::get_record(const Rid& rid, Context* context) const {
    auto key = lsm::encode_record_key(table_id_, rid.row_id);
    auto val = engine_->get(key);
    if (!val.has_value()) {
        return nullptr;
    }
    auto rec = std::make_unique<RmRecord>(record_size_);
    int copy_len = std::min(static_cast<int>(val->size()), record_size_);
    std::memcpy(rec->data, val->data(), copy_len);
    return rec;
}

Rid RmFileHandle::insert_record(char* buf, Context* context) {
    int64_t row_id = next_row_id_.fetch_add(1);
    Rid rid(row_id);
    auto key = lsm::encode_record_key(table_id_, row_id);
    std::string value(buf, record_size_);
    engine_->put(key, value);
    return rid;
}

void RmFileHandle::insert_record(const Rid& rid, char* buf) {
    auto key = lsm::encode_record_key(table_id_, rid.row_id);
    std::string value(buf, record_size_);
    engine_->put(key, value);
    // Update next_row_id if needed
    int64_t expected = next_row_id_.load();
    while (rid.row_id >= expected) {
        if (next_row_id_.compare_exchange_weak(expected, rid.row_id + 1)) break;
    }
}

void RmFileHandle::delete_record(const Rid& rid, Context* context) {
    auto key = lsm::encode_record_key(table_id_, rid.row_id);
    engine_->remove(key);
}

void RmFileHandle::update_record(const Rid& rid, char* buf, Context* context) {
    auto key = lsm::encode_record_key(table_id_, rid.row_id);
    std::string value(buf, record_size_);
    engine_->put(key, value);
}
