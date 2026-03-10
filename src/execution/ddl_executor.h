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

#include "system/sm.h"
#include "optimizer/plan.h"
#include "common/context.h"

class DDLExecutor {
    SmManager* sm_manager_;
public:
    explicit DDLExecutor(SmManager* sm_manager) : sm_manager_(sm_manager) {}

    void execute(std::shared_ptr<Plan> plan, Context* context) {
        if (auto x = std::dynamic_pointer_cast<DDLPlan>(plan)) {
            switch(x->tag) {
                case T_CreateTable:
                    sm_manager_->create_table(x->tab_name_, x->cols_, context);
                    break;
                case T_DropTable:
                    sm_manager_->drop_table(x->tab_name_, context);
                    break;
                case T_CreateIndex:
                    sm_manager_->create_index(x->tab_name_, x->tab_col_names_, context);
                    break;
                case T_DropIndex:
                    sm_manager_->drop_index(x->tab_name_, x->tab_col_names_, context);
                    break;
                default:
                    throw InternalError("Unexpected field type");
                    break;
            }
        }
    }
};
