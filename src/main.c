#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "config.h"
#include "net/tcp_server.h"
#include "server/connection.h"
#include "signals.h"
#include "util/log.h"

// Checks that DOCUMENT_ROOT is a folder and logs its absolute path. Without
// this check, a typo in DOCUMENT_ROOT would only show up as a 404 for every
// request. Returns 0, or -1 after logging why.
static int check_document_root(void) {
    char absolute_path[PATH_MAX];
    struct stat info;

    if (realpath(DOCUMENT_ROOT, absolute_path) == NULL || stat(absolute_path, &info) != 0) {
        log_error("Can't serve files from %s: %s", DOCUMENT_ROOT, strerror(errno));
        return -1;
    }
    if (!S_ISDIR(info.st_mode)) {
        log_error("Can't serve files from %s: %s", DOCUMENT_ROOT, strerror(ENOTDIR));
        return -1;
    }

    log_info("Serving files from %s", absolute_path);
    return 0;
}

int main(void) {
    signals_setup();

    if (check_document_root() != 0) {
        return EXIT_FAILURE;
    }

    TcpServer server;
    if (tcp_server_open(&server, SERVER_PORT, LISTEN_BACKLOG) != 0) {
        log_error("Can't listen on port %d: %s", SERVER_PORT, strerror(errno));
        return EXIT_FAILURE;
    }
    log_info("Listening on http://localhost:%d", SERVER_PORT);

    // One client at a time: accept, answer, close, repeat
    while (!signals_stop_requested()) {
        int client_fd = tcp_server_accept(&server);
        if (client_fd < 0) {
            // EINTR: Ctrl+C interrupted the wait. Not an error: the loop
            // checks the stop flag again.
            if (errno != EINTR) {
                log_error("Can't accept a connection: %s", strerror(errno));
            }
            continue;
        }

        connection_handle(client_fd);
        close(client_fd);
    }

    log_info("Shutting down");
    tcp_server_close(&server);
    log_info("Server stopped");

    return EXIT_SUCCESS;
}
