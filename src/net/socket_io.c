#include "net/socket_io.h"

#include <errno.h>
#include <sys/socket.h>

ssize_t socket_receive_text(int socket_fd, char *buffer, size_t size) {
    // Keep one byte free for the '\0' terminator
    ssize_t received = recv(socket_fd, buffer, size - 1, 0);

    if (received >= 0) {
        buffer[received] = '\0';
    }

    return received;
}

int socket_send_all(int socket_fd, const void *data, size_t length) {
    const char *next_byte = data;

    while (length > 0) {
        ssize_t sent = send(socket_fd, next_byte, length, 0);

        if (sent < 0) {
            if (errno == EINTR) {
                continue; // a signal arrived before anything was sent: try again
            }
            return -1; // usually the client closed the connection (EPIPE, ECONNRESET)
        }

        next_byte += sent;
        length -= (size_t)sent;
    }

    return 0;
}
