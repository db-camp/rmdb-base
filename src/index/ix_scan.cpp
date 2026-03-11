/* Copyright (c) 2023 Renmin University of China
RMDB is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
        http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include "ix_scan.h"

void IxScan::next() {
    if (iter_ && iter_->valid()) {
        iter_->next();
    }
}

bool IxScan::is_end() const {
    return !iter_ || !iter_->valid();
}

Rid IxScan::rid() const {
    if (!iter_ || !iter_->valid()) return Rid(-1);
    return lsm::decode_rid_from_index_key(iter_->key(), col_tot_len_);
}

std::string IxScan::get_key() const {
    if (!iter_ || !iter_->valid()) return "";
    const auto& k = iter_->key();
    // key format: [index_id(4B) | col_values(col_tot_len_) | row_id(8B)]
    if (static_cast<int>(k.size()) < 4 + col_tot_len_) return "";
    return k.substr(4, col_tot_len_);
}
