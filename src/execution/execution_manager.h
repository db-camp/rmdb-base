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

#include <cassert>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "execution_defs.h"
#include "record/rm.h"
#include "system/sm.h"
#include "common/context.h"
#include "common/common.h"
#include "optimizer/plan.h"
#include "executor_abstract.h"
#include "transaction/transaction_manager.h"
#include "optimizer/planner.h"
#include "ddl_executor.h"
#include "command_executor.h"
#include "result_formatter.h"

class Planner;

class QlManager {
   private:
    DDLExecutor ddl_;
    CommandExecutor cmd_;

   public:
    QlManager(SmManager *sm_manager, TransactionManager *txn_mgr, Planner *planner)
        : ddl_(sm_manager), cmd_(sm_manager, txn_mgr, planner) {}

    void run_mutli_query(std::shared_ptr<Plan> plan, Context *context) {
        ddl_.execute(plan, context);
    }

    void run_cmd_utility(std::shared_ptr<Plan> plan, txn_id_t *txn_id, Context *context) {
        cmd_.execute(plan, txn_id, context);
    }

    void select_from(std::unique_ptr<AbstractExecutor> executorTreeRoot, std::vector<TabCol> sel_cols,
                        Context *context) {
        ResultFormatter::format_select(executorTreeRoot.get(), sel_cols, context);
    }

    void run_dml(std::unique_ptr<AbstractExecutor> exec) {
        exec->Next();
    }
};
