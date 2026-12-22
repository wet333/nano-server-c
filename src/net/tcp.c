#include "net/tcp.h"

#include <errno.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

int tcp_listen(int port, int backlog) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return -1;
    }

    // SO_REUSEADDR allows binding the port again right after a restart, while
    // connections of the previous run are still in the TIME_WAIT state
    int reuse = 1;
    struct sockaddr_in address = {
        .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = INADDR_ANY,
    };
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == 0
        && bind(fd, (struct sockaddr *)&address, sizeof(address)) == 0
        && listen(fd, backlog) == 0) {
        return fd;
    }

    int reason = errno; // close() could change it
    close(fd);
    errno = reason;
    return -1;
}

bool tcp_set_timeout(int fd, int seconds) {
    struct timeval timeout = { .tv_sec = seconds };
    return setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0
        && setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) == 0;
}

bool tcp_send_all(int fd, const void *data, size_t length) {
    const char *next = data;
    while (length > 0) {
        ssize_t sent = send(fd, next, length, 0);
        if (sent > 0) {
            next += sent;
            length -= (size_t)sent;
        } else if (sent < 0 && errno != EINTR) { // EINTR: a signal arrived, try again
            return false;
        }
    }
    return true;
}
