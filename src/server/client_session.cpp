/* Copyright (c) 2023 Renmin University of China
RMDB is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
        http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include "client_session.h"

#include <unistd.h>
#include <cstring>
#include <iostream>
#include <fstream>

#include "errors.h"
#include "optimizer/plan.h"

// Parser externs
extern int yyparse();
extern FILE* yyin;

typedef struct yy_buffer_state* YY_BUFFER_STATE;
extern YY_BUFFER_STATE yy_scan_string(const char* str);
extern void yy_delete_buffer(YY_BUFFER_STATE buffer);

void ClientSession::set_transaction(Context* context) {
    context->txn_ = ctx_.txn_manager->get_transaction(txn_id_);
    if (context->txn_ == nullptr || context->txn_->get_state() == TransactionState::COMMITTED ||
        context->txn_->get_state() == TransactionState::ABORTED) {
        context->txn_ = ctx_.txn_manager->begin(nullptr, context->log_mgr_);
        txn_id_ = context->txn_->get_transaction_id();
        context->txn_->set_txn_mode(false);
    }
}

void ClientSession::run() {
    int i_recvBytes;
    char data_recv[BUFFER_LENGTH];
    char* data_send = new char[BUFFER_LENGTH];
    int offset = 0;

    std::string output = "establish client connection, sockfd: " + std::to_string(fd_) + "\n";
    std::cout << output;

    while (true) {
        std::cout << "Waiting for request..." << std::endl;
        memset(data_recv, 0, BUFFER_LENGTH);

        i_recvBytes = read(fd_, data_recv, BUFFER_LENGTH);

        if (i_recvBytes == 0) {
            std::cout << "Maybe the client has closed" << std::endl;
            break;
        }
        if (i_recvBytes == -1) {
            std::cout << "Client read error!" << std::endl;
            break;
        }

        printf("i_recvBytes: %d \n ", i_recvBytes);

        if (strcmp(data_recv, "exit") == 0) {
            std::cout << "Client exit." << std::endl;
            break;
        }
        if (strcmp(data_recv, "crash") == 0) {
            std::cout << "Server crash" << std::endl;
            exit(1);
        }

        std::cout << "Read from client " << fd_ << ": " << data_recv << std::endl;

        memset(data_send, '\0', BUFFER_LENGTH);
        offset = 0;

        Context *context = new Context(ctx_.lock_manager.get(), ctx_.log_manager.get(), nullptr, data_send, &offset);
        context->output_ = ctx_.output.get();
        set_transaction(context);

        bool finish_analyze = false;
        std::unique_lock<std::mutex> lock(ctx_.parser_mutex);
        YY_BUFFER_STATE buf = yy_scan_string(data_recv);
        if (yyparse() == 0) {
            if (ast::parse_tree != nullptr) {
                try {
                    // analyze and rewrite
                    std::shared_ptr<Query> query = ctx_.analyze->do_analyze(ast::parse_tree);
                    yy_delete_buffer(buf);
                    finish_analyze = true;
                    lock.unlock();
                    // optimizer
                    std::shared_ptr<Plan> plan = ctx_.optimizer->plan_query(query, context);
                    // portal
                    std::shared_ptr<PortalStmt> portalStmt = ctx_.portal->start(plan, context);
                    ctx_.portal->run(portalStmt, ctx_.ql_manager.get(), &txn_id_, context);
                    ctx_.portal->drop();
                } catch (TransactionAbortException &e) {
                    std::string str = "abort\n";
                    memcpy(data_send, str.c_str(), str.length());
                    data_send[str.length()] = '\0';
                    offset = str.length();

                    ctx_.txn_manager->abort(context->txn_, ctx_.log_manager.get());
                    std::cout << e.GetInfo() << std::endl;

                    if (context->output_) {
                        context->output_->write_abort();
                    }
                } catch (RMDBError &e) {
                    std::cerr << e.what() << std::endl;

                    memcpy(data_send, e.what(), e.get_msg_len());
                    data_send[e.get_msg_len()] = '\n';
                    data_send[e.get_msg_len() + 1] = '\0';
                    offset = e.get_msg_len() + 1;

                    if (context->output_) {
                        context->output_->write_failure();
                    }
                }
            }
        }
        if (!finish_analyze) {
            yy_delete_buffer(buf);
            lock.unlock();
        }

        if (write(fd_, data_send, offset + 1) == -1) {
            delete context;
            break;
        }
        // Auto-commit single statements
        if (context->txn_->get_txn_mode() == false) {
            ctx_.txn_manager->commit(context->txn_, context->log_mgr_);
        }
        delete context;
    }

    delete[] data_send;
    std::cout << "Terminating current client_connection..." << std::endl;
    close(fd_);
}
