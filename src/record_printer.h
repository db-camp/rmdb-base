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
#include <iostream>
#include <iomanip>
#include <string>
#include <sstream>
#include "common/context.h"
#include "common/config.h"

#define RECORD_COUNT_LENGTH 40

class RecordPrinter {
    static constexpr size_t COL_WIDTH = 16;
    size_t num_cols;
public:
    RecordPrinter(size_t num_cols_) : num_cols(num_cols_) {
        assert(num_cols_ > 0);
    }

    void print_separator(Context *context) const {
        ResponseBuffer* resp = context->response_;
        if (!resp) return;
        for (size_t i = 0; i < num_cols; i++) {
            std::string str = "+" + std::string(COL_WIDTH + 2, '-');
            if (!resp->ellipsis && *resp->offset + RECORD_COUNT_LENGTH + (int)str.length() < BUFFER_LENGTH) {
                memcpy(resp->data + *resp->offset, str.c_str(), str.length());
                *resp->offset += str.length();
            } else {
                resp->ellipsis = true;
            }
        }
        std::string str = "+\n";
        if (!resp->ellipsis && *resp->offset + RECORD_COUNT_LENGTH + (int)str.length() < BUFFER_LENGTH) {
            memcpy(resp->data + *resp->offset, str.c_str(), str.length());
            *resp->offset += str.length();
        } else {
            resp->ellipsis = true;
        }
    }

    void print_record(const std::vector<std::string> &rec_str, Context *context) const {
        ResponseBuffer* resp = context->response_;
        if (!resp) return;
        assert(rec_str.size() == num_cols);
        for (auto col: rec_str) {
            if (col.size() > COL_WIDTH) {
                col = col.substr(0, COL_WIDTH - 3) + "...";
            }
            std::stringstream ss;
            ss << "| " << std::setw(COL_WIDTH) << col << " ";
            if (!resp->ellipsis && *resp->offset + RECORD_COUNT_LENGTH + (int)ss.str().length() < BUFFER_LENGTH) {
                memcpy(resp->data + *resp->offset, ss.str().c_str(), ss.str().length());
                *resp->offset += ss.str().length();
            } else {
                resp->ellipsis = true;
            }
        }
        std::string str = "|\n";
        if (!resp->ellipsis && *resp->offset + RECORD_COUNT_LENGTH + (int)str.length() < BUFFER_LENGTH) {
            memcpy(resp->data + *resp->offset, str.c_str(), str.length());
            *resp->offset += str.length();
        }
    }

    static void print_record_count(size_t num_rec, Context *context) {
        ResponseBuffer* resp = context->response_;
        if (!resp) return;
        std::string str = "";
        if (resp->ellipsis) {
            str = "... ...\n";
        }
        str += "Total record(s): " + std::to_string(num_rec) + '\n';
        memcpy(resp->data + *resp->offset, str.c_str(), str.length());
        *resp->offset += str.length();
    }
};
