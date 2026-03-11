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

#include "index/ix.h"
#include "record/rm_file_handle.h"
#include "sm_defs.h"
#include "sm_meta.h"
#include "common/context.h"
#include "common/common.h"
#include "lsm/lsm_engine.h"

class Context;

class SmManager {
   public:
    DbMeta db_;
    std::unordered_map<std::string, std::unique_ptr<RmFileHandle>> fhs_;
    std::unordered_map<std::string, std::unique_ptr<IxIndexHandle>> ihs_;

   private:
    RmManager* rm_manager_;
    IxManager* ix_manager_;
    lsm::LsmEngine* lsm_engine_;

   public:
    SmManager(RmManager* rm_manager, IxManager* ix_manager, lsm::LsmEngine* lsm_engine)
        : rm_manager_(rm_manager), ix_manager_(ix_manager), lsm_engine_(lsm_engine) {}

    ~SmManager() {}

    TabMeta& get_table(const std::string& tab_name) { return db_.get_table(tab_name); }
    RmFileHandle* get_file_handle(const std::string& tab_name) { return fhs_.at(tab_name).get(); }
    IxIndexHandle* get_index_handle(const std::string& index_name) { return ihs_.at(index_name).get(); }

    RmManager* get_rm_manager() { return rm_manager_; }
    IxManager* get_ix_manager() { return ix_manager_; }
    lsm::LsmEngine* get_lsm_engine() { return lsm_engine_; }

    bool is_dir(const std::string& db_name);

    void create_db(const std::string& db_name);
    void drop_db(const std::string& db_name);
    void open_db(const std::string& db_name);
    void close_db();
    void flush_meta();

    void show_tables(Context* context);
    void desc_table(const std::string& tab_name, Context* context);

    void create_table(const std::string& tab_name, const std::vector<ColDef>& col_defs, Context* context);
    void drop_table(const std::string& tab_name, Context* context);

    void create_index(const std::string& tab_name, const std::vector<std::string>& col_names, Context* context);
    void drop_index(const std::string& tab_name, const std::vector<std::string>& col_names, Context* context);
    void drop_index(const std::string& tab_name, const std::vector<ColMeta>& col_names, Context* context);
};
