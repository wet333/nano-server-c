// Tests for server/connection.c: one request in, the bytes of one response
// out. A socketpair() stands in for the network: connection_handle() gets one
// end and the test is the client on the other. No port is opened.
//
// Paths are relative to the project root, where `make test` runs.

#include <sys/socket.h>
#include <unistd.h>

#include "config.h"
#include "server/connection.h"
#include "test.h"

#define HELLO_PATH "/tests/fixtures/site/hello.txt"

static char response[8192]; // of the last exchange()

// Sends `request`, serves it, and reads the whole response into `response`
static void exchange(const char *request) {
    int fds[2];
    response[0] = '\0';
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0) {
        return;
    }

    // The request is small: it waits in the socket until it is read
    CHECK_INT(write(fds[0], request, strlen(request)), strlen(request));
    shutdown(fds[0], SHUT_WR);
    connection_handle(fds[1]);
    close(fds[1]);

    size_t total = 0;
    ssize_t received;
    while ((received = read(fds[0], response + total, sizeof(response) - 1 - total)) > 0) {
        total += (size_t)received;
    }
    response[total] = '\0';
    close(fds[0]);
}

static void check_starts_with(const char *prefix) {
    char start[64] = "";
    strncpy(start, response, strlen(prefix));
    CHECK_STR(start, prefix);
}

static void test_get_and_head(void) {
    static const char HEAD[] =
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/plain; charset=UTF-8\r\n"
        "Content-Length: 23\r\n"
        "Connection: close\r\n"
        "Server: " SERVER_NAME "\r\n"
        "Server-Token: 987654321\r\n"
        "\r\n";
    char head_and_body[sizeof(HEAD) + 23];
    snprintf(head_and_body, sizeof(head_and_body), "%sHello from a test file\n", HEAD);

    exchange("GET " HELLO_PATH " HTTP/1.1\r\nHost: localhost\r\n\r\n");
    CHECK_STR(response, head_and_body);
    exchange("HEAD " HELLO_PATH " HTTP/1.1\r\n\r\n");
    CHECK_STR(response, HEAD);

    // The query string doesn't change which file is served, even with a ".."
    exchange("GET " HELLO_PATH "?v=1&from=/../x HTTP/1.1\r\n\r\n");
    CHECK_STR(response, head_and_body);
}

static void test_errors(void) {
    exchange("POST " HELLO_PATH " HTTP/1.1\r\nContent-Length: 0\r\n\r\n");
    check_starts_with("HTTP/1.1 405 Method Not Allowed\r\n");
    CHECK(strstr(response, "\r\nAllow: GET, HEAD\r\n") != NULL);

    exchange("BREW /pot HTTP/1.1\r\n\r\n");
    check_starts_with("HTTP/1.1 501 Not Implemented\r\n");
    exchange("HELLO\r\n\r\n");
    check_starts_with("HTTP/1.1 501 Not Implemented\r\n");
    exchange("GET /tests/fixtures/site/sub HTTP/1.1\r\n\r\n");
    check_starts_with("HTTP/1.1 404 Not Found\r\n");

    exchange(""); // connects and closes without a request: no response
    CHECK_STR(response, "");
}

// The server reads REQUEST_MAX_BYTES bytes, the last one included. One byte
// more is cut: the path ends in "hello.tx", which doesn't exist. The kernel
// reads "./////tests/..." as "./tests/...", so the slashes only add length.
static void test_request_size_limit(void) {
    static char request[REQUEST_MAX_BYTES + 2];

    for (int extra = 0; extra <= 1; extra++) {
        size_t path_start = REQUEST_MAX_BYTES + extra - strlen(HELLO_PATH);
        memset(request, '/', path_start);
        memcpy(request, "GET /.", 6);
        strcpy(request + path_start, HELLO_PATH);
        exchange(request);
        check_starts_with(extra == 0 ? "HTTP/1.1 200 OK\r\n" : "HTTP/1.1 404 Not Found\r\n");
    }
}

int main(void) {
    test_get_and_head();
    test_errors();
    test_request_size_limit();
    return TEST_REPORT();
}
