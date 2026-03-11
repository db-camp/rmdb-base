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

#include <cstring>
#include <memory>
#include <vector>

#include "errors.h"
#include "ix_defs.h"
#include "lsm/lsm_engine.h"
#include "lsm/key_encoding.h"
#include "transaction/transaction.h"

inline int ix_compare(const char *a, const char *b, ColType type, int col_len) {
    switch (type) {
        case TYPE_INT: {
            int ia = *(int *)a;
            int ib = *(int *)b;
            return (ia < ib) ? -1 : ((ia > ib) ? 1 : 0);
        }
        case TYPE_FLOAT: {
            float fa = *(float *)a;
            float fb = *(float *)b;
            return (fa < fb) ? -1 : ((fa > fb) ? 1 : 0);
        }
        case TYPE_STRING:
            return memcmp(a, b, col_len);
        default:
            throw InternalError("Unexpected data type");
    }
}

inline int ix_compare(const char* a, const char* b, const std::vector<ColType>& col_types, const std::vector<int>& col_lens) {
    int offset = 0;
    for(size_t i = 0; i < col_types.size(); ++i) {
        int res = ix_compare(a + offset, b + offset, col_types[i], col_lens[i]);
        if(res != 0) return res;
        offset += col_lens[i];
    }
    return 0;
}

class IxScan;

class IxIndexHandle {
    friend class IxScan;
    friend class IxManager;

public:
    IxIndexHandle(lsm::LsmEngine* engine, int index_id, int col_tot_len,
                  std::vector<ColType> col_types, std::vector<int> col_lens)
        : engine_(engine), index_id_(index_id), col_tot_len_(col_tot_len),
          col_types_(std::move(col_types)), col_lens_(std::move(col_lens)) {}

    // Insert an index entry: key = column values, value = rid
    page_id_t insert_entry(const char* key, const Rid& value, Transaction* transaction);

    // Delete an index entry
    bool delete_entry(const char* key, Transaction* transaction);

    // Point lookup
    bool get_value(const char* key, std::vector<Rid>* result, Transaction* transaction);

    // Range bounds (for compatibility with executor)
    Iid lower_bound(const char* key);
    Iid upper_bound(const char* key);
    Iid leaf_end() const;
    Iid leaf_begin() const;

    // Get rid at position (for compatibility)
    Rid get_rid(const Iid& iid) const;

    // Create scan for executor use
    std::unique_ptr<IxScan> create_scan(const char* lower_key, const char* upper_key);

    int get_index_id() const { return index_id_; }
    int get_col_tot_len() const { return col_tot_len_; }
    const std::vector<ColType>& get_col_types() const { return col_types_; }
    const std::vector<int>& get_col_lens() const { return col_lens_; }

private:
    lsm::LsmEngine* engine_;
    int index_id_;
    int col_tot_len_;
    std::vector<ColType> col_types_;
    std::vector<int> col_lens_;
};
