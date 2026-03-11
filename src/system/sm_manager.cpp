/* Copyright (c) 2023 Renmin University of China
RMDB is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
        http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include "sm_manager.h"

#include <sys/stat.h>
#include <unistd.h>

#include <fstream>

#include "index/ix.h"
#include "record/rm.h"
#include "record_printer.h"
#include "server/output_writer.h"
#include "lsm/key_encoding.h"

bool SmManager::is_dir(const std::string& db_name) {
    struct stat st;
    return stat(db_name.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

void SmManager::create_db(const std::string& db_name) {
    if (is_dir(db_name)) {
        throw DatabaseExistsError(db_name);
    }
    std::string cmd = "mkdir " + db_name;
    if (system(cmd.c_str()) < 0) {
        throw UnixError();
    }
    if (chdir(db_name.c_str()) < 0) {
        throw UnixError();
    }
    DbMeta *new_db = new DbMeta();
    new_db->name_ = db_name;

    std::ofstream ofs(DB_META_NAME);
    ofs << *new_db;
    delete new_db;

    if (chdir("..") < 0) {
        throw UnixError();
    }
}

void SmManager::drop_db(const std::string& db_name) {
    if (!is_dir(db_name)) {
        throw DatabaseNotFoundError(db_name);
    }
    std::string cmd = "rm -r " + db_name;
    if (system(cmd.c_str()) < 0) {
        throw UnixError();
    }
}

void SmManager::open_db(const std::string& db_name) {
    if (!is_dir(db_name)) {
        throw DatabaseNotFoundError(db_name);
    }
    if (chdir(db_name.c_str()) < 0) {
        throw UnixError();
    }

    // Read metadata
    std::ifstream ifs(DB_META_NAME);
    ifs >> db_;

    // Open all tables
    for (auto& [tab_name, tab] : db_.tabs_) {
        int record_size = 0;
        for (auto& col : tab.cols) {
            record_size = std::max(record_size, col.offset + col.len);
        }
        fhs_[tab_name] = rm_manager_->open_file(tab.table_id, record_size, tab.next_row_id);

        // Open all indexes for this table
        for (auto& index : tab.indexes) {
            auto index_name = ix_manager_->get_index_name(tab_name, index.cols);
            ihs_[index_name] = ix_manager_->open_index(index.index_id, index.cols);
        }
    }
}

void SmManager::flush_meta() {
    // Update next_row_id in TabMeta from RmFileHandle
    for (auto& [tab_name, fh] : fhs_) {
        if (db_.tabs_.count(tab_name)) {
            db_.tabs_[tab_name].next_row_id = fh->get_next_row_id();
        }
    }
    std::ofstream ofs(DB_META_NAME);
    ofs << db_;
}

void SmManager::close_db() {
    flush_meta();
    fhs_.clear();
    ihs_.clear();
    if (chdir("..") < 0) {
        throw UnixError();
    }
}

void SmManager::show_tables(Context* context) {
    RecordPrinter printer(1);
    printer.print_separator(context);
    printer.print_record({"Tables"}, context);
    printer.print_separator(context);
    if (context->output_) {
        context->output_->write_line("| Tables |\n");
    }
    for (auto &entry : db_.tabs_) {
        auto &tab = entry.second;
        printer.print_record({tab.name}, context);
        if (context->output_) {
            context->output_->write_line("| " + tab.name + " |\n");
        }
    }
    printer.print_separator(context);
}

void SmManager::desc_table(const std::string& tab_name, Context* context) {
    TabMeta &tab = db_.get_table(tab_name);

    std::vector<std::string> captions = {"Field", "Type", "Index"};
    RecordPrinter printer(captions.size());
    printer.print_separator(context);
    printer.print_record(captions, context);
    printer.print_separator(context);
    for (auto &col : tab.cols) {
        std::vector<std::string> field_info = {col.name, coltype2str(col.type), col.index ? "YES" : "NO"};
        printer.print_record(field_info, context);
    }
    printer.print_separator(context);
}

void SmManager::create_table(const std::string& tab_name, const std::vector<ColDef>& col_defs, Context* context) {
    if (db_.is_table(tab_name)) {
        throw TableExistsError(tab_name);
    }

    int curr_offset = 0;
    TabMeta tab;
    tab.name = tab_name;
    tab.table_id = db_.next_table_id_++;
    tab.next_row_id = 0;

    for (auto &col_def : col_defs) {
        ColMeta col = {.tab_name = tab_name,
                       .name = col_def.name,
                       .type = col_def.type,
                       .len = col_def.len,
                       .offset = curr_offset,
                       .index = false};
        curr_offset += col_def.len;
        tab.cols.push_back(col);
    }

    int record_size = curr_offset;
    rm_manager_->create_file(tab_name, record_size);
    db_.tabs_[tab_name] = tab;
    fhs_.emplace(tab_name, rm_manager_->open_file(tab.table_id, record_size, 0));

    flush_meta();
}

void SmManager::drop_table(const std::string& tab_name, Context* context) {
    if (!db_.is_table(tab_name)) {
        throw TableNotFoundError(tab_name);
    }

    auto& tab = db_.get_table(tab_name);

    // Drop all indexes first
    for (auto& index : tab.indexes) {
        auto prefix = lsm::index_key_prefix(index.index_id);
        auto prefix_end = lsm::index_key_prefix_end(index.index_id);
        lsm_engine_->remove_prefix(prefix, prefix_end);

        auto index_name = ix_manager_->get_index_name(tab_name, index.cols);
        ihs_.erase(index_name);
    }

    // Delete all record data
    auto prefix = lsm::record_key_prefix(tab.table_id);
    auto prefix_end = lsm::record_key_prefix_end(tab.table_id);
    lsm_engine_->remove_prefix(prefix, prefix_end);

    fhs_.erase(tab_name);
    db_.tabs_.erase(tab_name);
    flush_meta();
}

void SmManager::create_index(const std::string& tab_name, const std::vector<std::string>& col_names, Context* context) {
    auto& tab = db_.get_table(tab_name);

    if (tab.is_index(col_names)) {
        throw IndexExistsError(tab_name, col_names);
    }

    IndexMeta index;
    index.tab_name = tab_name;
    index.col_num = static_cast<int>(col_names.size());
    index.col_tot_len = 0;
    index.index_id = db_.next_index_id_++;

    for (auto& col_name : col_names) {
        auto col_meta = *tab.get_col(col_name);
        index.cols.push_back(col_meta);
        index.col_tot_len += col_meta.len;
    }

    auto index_name = ix_manager_->get_index_name(tab_name, col_names);
    auto ih = ix_manager_->open_index(index.index_id, index.cols);

    // Populate index from existing records
    auto* fh = fhs_.at(tab_name).get();
    RmScan scan(fh);
    while (!scan.is_end()) {
        auto rec = fh->get_record(scan.rid(), nullptr);
        if (rec) {
            // Build index key from record columns
            std::vector<char> key_buf(index.col_tot_len);
            int offset = 0;
            for (auto& col : index.cols) {
                std::memcpy(key_buf.data() + offset, rec->data + col.offset, col.len);
                offset += col.len;
            }
            ih->insert_entry(key_buf.data(), scan.rid(), nullptr);
        }
        scan.next();
    }

    ihs_[index_name] = std::move(ih);
    tab.indexes.push_back(index);
    flush_meta();
}

void SmManager::drop_index(const std::string& tab_name, const std::vector<std::string>& col_names, Context* context) {
    auto& tab = db_.get_table(tab_name);
    auto index_meta = tab.get_index_meta(col_names);

    // Range-delete all index keys
    auto prefix = lsm::index_key_prefix(index_meta->index_id);
    auto prefix_end = lsm::index_key_prefix_end(index_meta->index_id);
    lsm_engine_->remove_prefix(prefix, prefix_end);

    auto index_name = ix_manager_->get_index_name(tab_name, col_names);
    ihs_.erase(index_name);
    tab.indexes.erase(index_meta);
    flush_meta();
}

void SmManager::drop_index(const std::string& tab_name, const std::vector<ColMeta>& cols, Context* context) {
    std::vector<std::string> col_names;
    for (auto& col : cols) {
        col_names.push_back(col.name);
    }
    drop_index(tab_name, col_names, context);
}
