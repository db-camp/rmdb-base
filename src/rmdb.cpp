/* Copyright (c) 2023 Renmin University of China
RMDB is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
        http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include <netinet/in.h>
#include <signal.h>
#include <unistd.h>
#include <atomic>
#include <thread>

#include "errors.h"
#include "server/server_context.h"
#include "server/client_session.h"

#define SOCK_PORT 8765
#define MAX_CONN_LIMIT 8

static std::atomic<bool> should_exit{false};
static int server_sockfd = -1;

void sigint_handler(int signo) {
    should_exit = true;
    std::cout << "The Server receive Crtl+C, will been closed\n";
    // Unblock accept() by shutting down the listening socket
    if (server_sockfd != -1) {
        shutdown(server_sockfd, SHUT_RDWR);
    }
}

void start_server(ServerContext& ctx) {
    struct sockaddr_in s_addr_in {};

    server_sockfd = socket(AF_INET, SOCK_STREAM, 0);
    assert(server_sockfd != -1);
    int val = 1;
    setsockopt(server_sockfd, SOL_SOCKET, SO_REUSEADDR, &val, sizeof(val));

    memset(&s_addr_in, 0, sizeof(s_addr_in));
    s_addr_in.sin_family = AF_INET;
    s_addr_in.sin_addr.s_addr = htonl(INADDR_ANY);
    s_addr_in.sin_port = htons(SOCK_PORT);
    int fd_temp = bind(server_sockfd, (struct sockaddr *)(&s_addr_in), sizeof(s_addr_in));
    if (fd_temp == -1) {
        std::cout << "Bind error!" << std::endl;
        exit(1);
    }

    fd_temp = listen(server_sockfd, MAX_CONN_LIMIT);
    if (fd_temp == -1) {
        std::cout << "Listen error!" << std::endl;
        exit(1);
    }

    while (!should_exit) {
        std::cout << "Waiting for new connection..." << std::endl;
        struct sockaddr_in s_addr_client {};
        int client_length = sizeof(s_addr_client);

        int sockfd = accept(server_sockfd, (struct sockaddr *)(&s_addr_client), (socklen_t *)(&client_length));
        if (sockfd == -1) {
            if (should_exit) break;
            std::cout << "Accept error!" << std::endl;
            continue;
        }

        std::thread([&ctx, sockfd]() {
            ClientSession session(ctx, sockfd);
            session.run();
        }).detach();
    }

    std::cout << " Try to close all client-connection.\n";
    int ret = shutdown(server_sockfd, SHUT_WR);
    if (ret == -1) { printf("%s\n", strerror(errno)); }
    ctx.sm_manager->close_db();
    std::cout << " DB has been closed.\n";
    std::cout << "Server shuts down." << std::endl;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <database>" << std::endl;
        exit(1);
    }

    signal(SIGINT, sigint_handler);
    try {
        std::cout << "\n"
                     "  _____  __  __ _____  ____  \n"
                     " |  __ \\|  \\/  |  __ \\|  _ \\ \n"
                     " | |__) | \\  / | |  | | |_) |\n"
                     " |  _  /| |\\/| | |  | |  _ < \n"
                     " | | \\ \\| |  | | |__| | |_) |\n"
                     " |_|  \\_\\_|  |_|_____/|____/ \n"
                     "\n"
                     "Welcome to RMDB!\n"
                     "Type 'help;' for help.\n"
                     "\n";

        ServerContext ctx;

        std::string db_name = argv[1];
        if (!ctx.sm_manager->is_dir(db_name)) {
            ctx.sm_manager->create_db(db_name);
        }
        ctx.sm_manager->open_db(db_name);

        ctx.recovery->analyze();
        ctx.recovery->redo();
        ctx.recovery->undo();

        start_server(ctx);
    } catch (RMDBError &e) {
        std::cerr << e.what() << std::endl;
        exit(1);
    }
    return 0;
}
