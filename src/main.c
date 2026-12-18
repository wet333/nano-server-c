#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "config.h"
#include "handlers/connection.h"
#include "net/tcp_server.h"
#include "signals.h"

int main(void) {
    signals_setup();

    TcpServer server;
    if (tcp_server_open(&server, SERVER_PORT, LISTEN_BACKLOG) != 0) {
        return EXIT_FAILURE;
    }
    printf("Server initialized on port %d\n\n", SERVER_PORT);

    // One client at a time: accept, answer, close, repeat
    while (!signals_stop_requested()) {
        printf("Listening for connections...\n");

        int client_fd = tcp_server_accept(&server);
        if (client_fd < 0) {
            continue; // Ctrl+C or a failed accept(): check the stop flag again
        }

        connection_handle(client_fd);
        close(client_fd);
    }

    printf("\nShutting down...\n");
    tcp_server_close(&server);
    printf("Server socket closed.\n");

    return EXIT_SUCCESS;
}
