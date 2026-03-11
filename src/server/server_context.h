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
#include <mutex>

#include "optimizer/optimizer.h"
#include "optimizer/planner.h"
#include "recovery/log_recovery.h"
#include "portal.h"
#include "analyze/analyze.h"
#include "server/output_writer.h"
#include "lsm/lsm_engine.h"

struct ServerContext {
    std::unique_ptr<lsm::LsmEngine> lsm_engine;
    std::unique_ptr<DiskManager> disk_manager;
    std::unique_ptr<BufferPoolManager> buffer_pool_manager;
    std::unique_ptr<RmManager> rm_manager;
    std::unique_ptr<IxManager> ix_manager;
    std::unique_ptr<SmManager> sm_manager;
    std::unique_ptr<LockManager> lock_manager;
    std::unique_ptr<TransactionManager> txn_manager;
    std::unique_ptr<Planner> planner;
    std::unique_ptr<Optimizer> optimizer;
    std::unique_ptr<QlManager> ql_manager;
    std::unique_ptr<LogManager> log_manager;
    std::unique_ptr<RecoveryManager> recovery;
    std::unique_ptr<Portal> portal;
    std::unique_ptr<Analyze> analyze;
    std::unique_ptr<OutputWriter> output;

    std::mutex parser_mutex;

    explicit ServerContext() {
        // LSM engine is the primary storage; path will be set when opening DB
        lsm_engine = std::make_unique<lsm::LsmEngine>("lsm_data");

        disk_manager = std::make_unique<DiskManager>();
        buffer_pool_manager = std::make_unique<BufferPoolManager>(BUFFER_POOL_SIZE, disk_manager.get());
        rm_manager = std::make_unique<RmManager>(lsm_engine.get());
        ix_manager = std::make_unique<IxManager>(lsm_engine.get());
        sm_manager = std::make_unique<SmManager>(rm_manager.get(), ix_manager.get(), lsm_engine.get());
        lock_manager = std::make_unique<LockManager>();
        txn_manager = std::make_unique<TransactionManager>(lock_manager.get(), sm_manager.get());
        planner = std::make_unique<Planner>(sm_manager.get());
        optimizer = std::make_unique<Optimizer>(sm_manager.get(), planner.get());
        ql_manager = std::make_unique<QlManager>(sm_manager.get(), txn_manager.get(), nullptr);
        log_manager = std::make_unique<LogManager>(disk_manager.get());
        recovery = std::make_unique<RecoveryManager>(disk_manager.get(), buffer_pool_manager.get(), sm_manager.get());
        portal = std::make_unique<Portal>(sm_manager.get());
        analyze = std::make_unique<Analyze>(sm_manager.get());
        output = std::make_unique<OutputWriter>("output.txt");
    }
};
