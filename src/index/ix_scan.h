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
#include "ix_defs.h"
#include "lsm/lsm_iterator.h"
#include "lsm/key_encoding.h"

class IxScan : public RecScan {
public:
    IxScan(std::unique_ptr<lsm::LsmIterator> iter, int index_id, int col_tot_len)
        : iter_(std::move(iter)), index_id_(index_id), col_tot_len_(col_tot_len) {}

    void next() override;
    bool is_end() const override;
    Rid rid() const override;

    // Get the raw index key (col values portion) for condition checking
    std::string get_key() const;

private:
    std::unique_ptr<lsm::LsmIterator> iter_;
    int index_id_;
    int col_tot_len_;
};
