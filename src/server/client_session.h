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

#include "server/server_context.h"
#include "common/context.h"

class ClientSession {
    ServerContext& ctx_;
    int fd_;
    txn_id_t txn_id_ = INVALID_TXN_ID;

public:
    ClientSession(ServerContext& ctx, int fd) : ctx_(ctx), fd_(fd) {}

    void run();

private:
    void handle_query(const char* sql, char* data_send, int& offset);
    void set_transaction(Context* context);
};
