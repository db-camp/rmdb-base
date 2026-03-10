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

#include <fstream>
#include <mutex>
#include <string>

class OutputWriter {
    std::ofstream ofs_;
    std::mutex mu_;

public:
    explicit OutputWriter(const std::string& path)
        : ofs_(path, std::ios::out | std::ios::app) {}

    void write_line(const std::string& line) {
        std::lock_guard<std::mutex> lk(mu_);
        ofs_ << line;
        ofs_.flush();
    }

    void write_failure() {
        write_line("failure\n");
    }

    void write_abort() {
        write_line("abort\n");
    }
};
