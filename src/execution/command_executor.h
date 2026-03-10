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
#include "system/sm.h"
#include "optimizer/plan.h"
#include "optimizer/planner.h"
#include "common/context.h"
#include "transaction/transaction_manager.h"

extern const char *help_info;

class CommandExecutor {
    SmManager* sm_manager_;
    TransactionManager* txn_mgr_;
    Planner* planner_;
public:
    CommandExecutor(SmManager* sm_manager, TransactionManager* txn_mgr, Planner* planner)
        : sm_manager_(sm_manager), txn_mgr_(txn_mgr), planner_(planner) {}

    void execute(std::shared_ptr<Plan> plan, txn_id_t* txn_id, Context* context) {
        if (auto x = std::dynamic_pointer_cast<OtherPlan>(plan)) {
            switch(x->tag) {
                case T_Help:
                {
                    memcpy(context->data_send_ + *(context->offset_), help_info, strlen(help_info));
                    *(context->offset_) = strlen(help_info);
                    break;
                }
                case T_ShowTable:
                    sm_manager_->show_tables(context);
                    break;
                case T_DescTable:
                    sm_manager_->desc_table(x->tab_name_, context);
                    break;
                case T_Transaction_begin:
                    context->txn_->set_txn_mode(true);
                    break;
                case T_Transaction_commit:
                    context->txn_ = txn_mgr_->get_transaction(*txn_id);
                    txn_mgr_->commit(context->txn_, context->log_mgr_);
                    break;
                case T_Transaction_rollback:
                    context->txn_ = txn_mgr_->get_transaction(*txn_id);
                    txn_mgr_->abort(context->txn_, context->log_mgr_);
                    break;
                case T_Transaction_abort:
                    context->txn_ = txn_mgr_->get_transaction(*txn_id);
                    txn_mgr_->abort(context->txn_, context->log_mgr_);
                    break;
                default:
                    throw InternalError("Unexpected field type");
                    break;
            }
        } else if(auto x = std::dynamic_pointer_cast<SetKnobPlan>(plan)) {
            switch (x->set_knob_type_) {
                case ast::SetKnobType::EnableNestLoop:
                    planner_->set_enable_nestedloop_join(x->bool_value_);
                    break;
                case ast::SetKnobType::EnableSortMerge:
                    planner_->set_enable_sortmerge_join(x->bool_value_);
                    break;
                default:
                    throw RMDBError("Not implemented!\n");
                    break;
            }
        }
    }
};
