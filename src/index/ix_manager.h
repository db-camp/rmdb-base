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

#include <memory>
#include <string>

#include "system/sm_meta.h"
#include "ix_defs.h"
#include "ix_index_handle.h"
#include "lsm/lsm_engine.h"
#include "lsm/key_encoding.h"

class IxManager {
public:
    IxManager(lsm::LsmEngine* engine) : engine_(engine) {}

    std::string get_index_name(const std::string &filename, const std::vector<std::string>& index_cols) {
        std::string index_name = filename;
        for(size_t i = 0; i < index_cols.size(); ++i)
            index_name += "_" + index_cols[i];
        index_name += ".idx";
        return index_name;
    }

    std::string get_index_name(const std::string &filename, const std::vector<ColMeta>& index_cols) {
        std::string index_name = filename;
        for(size_t i = 0; i < index_cols.size(); ++i)
            index_name += "_" + index_cols[i].name;
        index_name += ".idx";
        return index_name;
    }

    // In LSM mode, index creation just registers metadata
    void create_index(const std::string &filename, const std::vector<ColMeta>& index_cols) {
        // No-op: metadata is managed by SmManager
    }

    void destroy_index(const std::string &filename, const std::vector<ColMeta>& index_cols) {
        // No-op: data removal via range delete in SmManager
    }

    void destroy_index(const std::string &filename, const std::vector<std::string>& index_cols) {
        // No-op
    }

    std::unique_ptr<IxIndexHandle> open_index(int index_id, const std::vector<ColMeta>& index_cols) {
        int col_tot_len = 0;
        std::vector<ColType> col_types;
        std::vector<int> col_lens;
        for (auto& col : index_cols) {
            col_types.push_back(col.type);
            col_lens.push_back(col.len);
            col_tot_len += col.len;
        }
        return std::make_unique<IxIndexHandle>(engine_, index_id, col_tot_len, col_types, col_lens);
    }

    void close_index(const IxIndexHandle* ih) {
        // No-op in LSM mode
    }

    bool exists(const std::string &filename, const std::vector<ColMeta>& index_cols) {
        return false;  // Not applicable in LSM mode; use metadata
    }

    bool exists(const std::string &filename, const std::vector<std::string>& index_cols) {
        return false;
    }

    lsm::LsmEngine* get_engine() { return engine_; }

private:
    lsm::LsmEngine* engine_;
};
