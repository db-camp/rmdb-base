/* Copyright (c) 2023 Renmin University of China
RMDB is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
        http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include "ix_index_handle.h"
#include "ix_scan.h"

page_id_t IxIndexHandle::insert_entry(const char* key, const Rid& value, Transaction* transaction) {
    auto idx_key = lsm::encode_index_key(index_id_, key, col_tot_len_, value.row_id);
    engine_->put(idx_key, "");  // value is empty for index entries
    return 0;
}

bool IxIndexHandle::delete_entry(const char* key, Transaction* transaction) {
    // We need to find the exact entry (key + row_id) to delete.
    // Scan with prefix to find matching entries.
    auto prefix = lsm::encode_index_key_prefix(index_id_, key, col_tot_len_);
    auto prefix_end = prefix;
    // Increment last byte to get exclusive upper bound
    prefix_end.push_back('\xFF');

    auto iter = engine_->scan(prefix, prefix_end);
    bool deleted = false;
    while (iter && iter->valid()) {
        // The key in the iterator contains index_id + col_values + row_id
        // We need to delete entries whose col_values match
        std::string cur_key = iter->key();
        iter->next();
        engine_->remove(cur_key);
        deleted = true;
        break;  // delete first match (should be unique for exact key+rid)
    }
    return deleted;
}

bool IxIndexHandle::get_value(const char* key, std::vector<Rid>* result, Transaction* transaction) {
    auto prefix = lsm::encode_index_key_prefix(index_id_, key, col_tot_len_);
    auto prefix_end = prefix;
    prefix_end.push_back('\xFF');

    auto iter = engine_->scan(prefix, prefix_end);
    bool found = false;
    while (iter && iter->valid()) {
        Rid rid = lsm::decode_rid_from_index_key(iter->key(), col_tot_len_);
        result->push_back(rid);
        found = true;
        iter->next();
    }
    return found;
}

Iid IxIndexHandle::lower_bound(const char* key) {
    // In LSM mode, Iid is not meaningful. Use create_scan instead.
    return Iid{0, 0};
}

Iid IxIndexHandle::upper_bound(const char* key) {
    return Iid{-1, -1};
}

Iid IxIndexHandle::leaf_end() const {
    return Iid{-1, -1};
}

Iid IxIndexHandle::leaf_begin() const {
    return Iid{0, 0};
}

Rid IxIndexHandle::get_rid(const Iid& iid) const {
    return Rid(-1);
}

std::unique_ptr<IxScan> IxIndexHandle::create_scan(const char* lower_key, const char* upper_key) {
    std::string start, end;

    if (lower_key) {
        start = lsm::encode_index_key_prefix(index_id_, lower_key, col_tot_len_);
    } else {
        start = lsm::index_key_prefix(index_id_);
    }

    if (upper_key) {
        end = lsm::encode_index_key_prefix(index_id_, upper_key, col_tot_len_);
        end.push_back('\xFF');  // exclusive upper bound past all row_ids
    } else {
        end = lsm::index_key_prefix_end(index_id_);
    }

    auto iter = engine_->scan(start, end);
    return std::make_unique<IxScan>(std::move(iter), index_id_, col_tot_len_);
}
