#include "net/tcp_server.h"

#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

// Reports why opening failed and releases the half-built socket
static int open_failed(TcpServer *server, const char *message) {
    perror(message);
    tcp_server_close(server);
    return -1;
}

int tcp_server_open(TcpServer *server, int port, int backlog) {
    server->port = port;

    server->socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server->socket_fd < 0) {
        return open_failed(server, "An error occurred while creating the server socket");
    }

    // Allow binding the port again right after a restart, while the
    // connections of the previous run still wait in the TIME_WAIT state
    int reuse_address = 1;
    if (setsockopt(server->socket_fd, SOL_SOCKET, SO_REUSEADDR, &reuse_address, sizeof(reuse_address)) < 0) {
        return open_failed(server, "Error while setting SO_REUSEADDR");
    }

    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY; // every network interface
    address.sin_port = htons(port);       // in network byte order

    if (bind(server->socket_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        return open_failed(server, "Error while trying to bind socket");
    }

    if (listen(server->socket_fd, backlog) < 0) {
        return open_failed(server, "Error when trying to start listening");
    }

    return 0;
}

int tcp_server_accept(const TcpServer *server) {
    // The client's address isn't used, so accept() doesn't need to fill one
    int client_fd = accept(server->socket_fd, NULL, NULL);

    // EINTR means that Ctrl+C interrupted the wait: not an error to report
    if (client_fd < 0 && errno != EINTR) {
        perror("Accept failed");
    }

    return client_fd;
}

void tcp_server_close(TcpServer *server) {
    if (server->socket_fd >= 0) {
        close(server->socket_fd);
        server->socket_fd = -1;
    }
}
