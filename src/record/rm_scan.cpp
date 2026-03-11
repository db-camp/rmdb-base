/* Copyright (c) 2023 Renmin University of China
RMDB is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
        http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include "rm_scan.h"
#include "rm_file_handle.h"

RmScan::RmScan(const RmFileHandle* file_handle)
    : table_id_(file_handle->get_table_id()), end_(false) {
    auto start = lsm::record_key_prefix(table_id_);
    auto end = lsm::record_key_prefix_end(table_id_);
    iter_ = file_handle->engine_->scan(start, end);
    if (iter_ && iter_->valid()) {
        auto [tid, row_id] = lsm::decode_record_key(iter_->key());
        rid_ = Rid(row_id);
    } else {
        end_ = true;
    }
}

void RmScan::next() {
    if (end_) return;
    iter_->next();
    if (iter_->valid()) {
        auto [tid, row_id] = lsm::decode_record_key(iter_->key());
        rid_ = Rid(row_id);
    } else {
        end_ = true;
    }
}

bool RmScan::is_end() const {
    return end_;
}

Rid RmScan::rid() const {
    return rid_;
}
