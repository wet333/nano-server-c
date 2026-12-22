#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "config.h"
#include "net/tcp.h"
#include "server/connection.h"
#include "util/log.h"

// volatile sig_atomic_t is the only type that a signal handler can write safely
static volatile sig_atomic_t stop_requested = 0;

static void request_stop(int signal_number) {
    (void)signal_number;
    stop_requested = 1;
}

int main(void) {
    // Ctrl+C and `kill` ask for a clean stop. No SA_RESTART: the signal must
    // interrupt a blocked accept(), so that the main loop sees the request.
    struct sigaction stop = { .sa_handler = request_stop };
    sigaction(SIGINT, &stop, NULL);
    sigaction(SIGTERM, &stop, NULL);
    // A client that disconnects makes send() fail instead of killing the server
    signal(SIGPIPE, SIG_IGN);

    // The final '/' makes access() fail if the root isn't a folder
    char root[PATH_MAX];
    if (realpath(DOCUMENT_ROOT, root) == NULL || access(DOCUMENT_ROOT "/", F_OK) != 0) {
        log_error("Can't serve files from %s: %s", DOCUMENT_ROOT, strerror(errno));
        return EXIT_FAILURE;
    }
    log_info("Serving files from %s", root);

    int server_fd = tcp_listen(SERVER_PORT, LISTEN_BACKLOG);
    if (server_fd < 0) {
        log_error("Can't listen on port %d: %s", SERVER_PORT, strerror(errno));
        return EXIT_FAILURE;
    }
    log_info("Listening on http://localhost:%d", SERVER_PORT);

    // One client at a time: accept, answer, close, repeat
    while (!stop_requested) {
        int client_fd = accept(server_fd, NULL, NULL);
        if (client_fd >= 0) {
            connection_handle(client_fd);
            close(client_fd);
        } else if (errno != EINTR) { // EINTR: Ctrl+C interrupted the wait
            log_error("Can't accept a connection: %s", strerror(errno));
        }
    }

    log_info("Shutting down");
    close(server_fd);
    log_info("Server stopped");
    return EXIT_SUCCESS;
}
