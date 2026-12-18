#ifndef NET_TCP_SERVER_H
#define NET_TCP_SERVER_H

// A listening IPv4 TCP socket. Knows nothing about HTTP, and prints nothing:
// on failure, a function returns -1 and errno says why.
typedef struct {
    int socket_fd;
    int port;
} TcpServer;

// Creates the socket, binds it to `port` on every network interface and
// starts listening. Returns 0, or -1 if a step failed: errno says why, such
// as EADDRINUSE when another program already uses the port.
int tcp_server_open(TcpServer *server, int port, int backlog);

// Blocks until a client connects and returns its socket. Returns -1 if
// accept() failed, or with errno EINTR if a signal (Ctrl+C) interrupted the
// wait.
int tcp_server_accept(const TcpServer *server);

// Closes the listening socket.
void tcp_server_close(TcpServer *server);

#endif
