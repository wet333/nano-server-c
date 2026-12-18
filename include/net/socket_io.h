#ifndef NET_SOCKET_IO_H
#define NET_SOCKET_IO_H

#include <stddef.h>
#include <sys/types.h>

// Makes recv() and send() on this socket give up after `seconds` without
// progress: they fail with errno EAGAIN. Returns 0, or -1 on error.
int socket_set_timeout(int socket_fd, int seconds);

// Receives up to `size - 1` bytes and ends them with '\0', so the result can
// be read as a string. Returns the number of bytes received, 0 if the client
// closed the connection, or -1 on error (errno says why).
ssize_t socket_receive_text(int socket_fd, char *buffer, size_t size);

// Sends all `length` bytes, calling send() again when it sends fewer.
// Returns 0, or -1 on error (errno says why).
int socket_send_all(int socket_fd, const void *data, size_t length);

#endif
