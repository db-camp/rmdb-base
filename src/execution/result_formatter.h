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

#include <string>
#include <vector>
#include "execution/executor_abstract.h"
#include "common/common.h"
#include "common/context.h"
#include "record_printer.h"
#include "server/output_writer.h"

class ResultFormatter {
public:
    static void format_select(AbstractExecutor* root,
                              const std::vector<TabCol>& sel_cols,
                              Context* context) {
        std::vector<std::string> captions;
        captions.reserve(sel_cols.size());
        for (auto &sel_col : sel_cols) {
            captions.push_back(sel_col.col_name);
        }

        // Print header into buffer
        RecordPrinter rec_printer(sel_cols.size());
        rec_printer.print_separator(context);
        rec_printer.print_record(captions, context);
        rec_printer.print_separator(context);

        // Print header into file
        if (context->output_) {
            std::string header = "|";
            for (size_t i = 0; i < captions.size(); ++i) {
                header += " " + captions[i] + " |";
            }
            header += "\n";
            context->output_->write_line(header);
        }

        // Print records
        size_t num_rec = 0;
        for (root->beginTuple(); !root->is_end(); root->nextTuple()) {
            auto Tuple = root->Next();
            std::vector<std::string> columns;
            for (auto &col : root->cols()) {
                std::string col_str;
                char *rec_buf = Tuple->data + col.offset;
                if (col.type == TYPE_INT) {
                    col_str = std::to_string(*(int *)rec_buf);
                } else if (col.type == TYPE_FLOAT) {
                    col_str = std::to_string(*(float *)rec_buf);
                } else if (col.type == TYPE_STRING) {
                    col_str = std::string((char *)rec_buf, col.len);
                    col_str.resize(strlen(col_str.c_str()));
                }
                columns.push_back(col_str);
            }
            // print record into buffer
            rec_printer.print_record(columns, context);
            // print record into file
            if (context->output_) {
                std::string line = "|";
                for (size_t i = 0; i < columns.size(); ++i) {
                    line += " " + columns[i] + " |";
                }
                line += "\n";
                context->output_->write_line(line);
            }
            num_rec++;
        }
        // Print footer into buffer
        rec_printer.print_separator(context);
        // Print record count into buffer
        RecordPrinter::print_record_count(num_rec, context);
    }
};
