#pragma once

#include <stdbool.h>
#include <stddef.h>

// The socket operations that take more than one system call. They know nothing
// about HTTP and print nothing: when one fails, errno says why.

// Returns a socket that listens on `port` on every network interface, or -1.
int tcp_listen(int port, int backlog);

// Makes recv() and send() fail with EAGAIN after `seconds` without progress.
bool tcp_set_timeout(int fd, int seconds);

// Sends all `length` bytes, calling send() again when it sends fewer.
bool tcp_send_all(int fd, const void *data, size_t length);
