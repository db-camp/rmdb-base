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
#include "rm_defs.h"
#include "rm_file_handle.h"
#include "lsm/lsm_engine.h"
#include "lsm/key_encoding.h"

class RmManager {
public:
    RmManager(lsm::LsmEngine* engine) : engine_(engine) {}

    // In LSM mode, create_file is a no-op (metadata is managed by SmManager)
    void create_file(const std::string& filename, int record_size) {
        if (record_size < 1 || record_size > RM_MAX_RECORD_SIZE) {
            throw InvalidRecordSizeError(record_size);
        }
        // No physical file creation needed; LSM engine manages storage
    }

    void destroy_file(const std::string& filename) {
        // No-op; data removal handled via range delete in SmManager
    }

    std::unique_ptr<RmFileHandle> open_file(int table_id, int record_size, int64_t next_row_id) {
        return std::make_unique<RmFileHandle>(engine_, table_id, record_size, next_row_id);
    }

    void close_file(const RmFileHandle* file_handle) {
        // No-op in LSM mode; persistence is handled by the engine
    }

    lsm::LsmEngine* get_engine() { return engine_; }

private:
    lsm::LsmEngine* engine_;
};
