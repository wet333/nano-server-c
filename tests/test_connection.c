// Tests for server/connection.c: one request in, the bytes of one response
// out. A socketpair() stands in for the network: connection_handle() gets one
// end, as it would get a client from accept(), and the test is the client on
// the other end. No port is opened.
//
// GET goes through the router to DOCUMENT_ROOT ("."), so paths are relative
// to the project root, where `make test` runs.

#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "config.h"
#include "server/connection.h"
#include "test.h"

#define HELLO_PATH "/tests/fixtures/site/hello.txt"
#define HELLO_BODY "Hello from a test file\n"

// Room for the largest response here: a small file and its head
static char response[8192];

// Sends `request` (its first `length` bytes), lets connection_handle() serve
// it, and reads the whole response into `response`. Returns its length.
static size_t exchange_bytes(const char *request, size_t length) {
    response[0] = '\0';

    int fds[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0) {
        return 0;
    }

    // The client writes its request and says it has nothing more to send.
    // The request is small, so it waits in the socket until it is read.
    if (length > 0 && write(fds[0], request, length) != (ssize_t)length) {
        close(fds[0]);
        close(fds[1]);
        return 0;
    }
    shutdown(fds[0], SHUT_WR);

    connection_handle(fds[1]);
    close(fds[1]); // what main() does after connection_handle()

    size_t total = 0;
    ssize_t received;
    while (total < sizeof(response) - 1
           && (received = read(fds[0], response + total, sizeof(response) - 1 - total)) > 0) {
        total += (size_t)received;
    }
    response[total] = '\0';
    close(fds[0]);
    return total;
}

static size_t exchange(const char *request) {
    return exchange_bytes(request, strlen(request));
}

static int starts_with(const char *text, const char *prefix) {
    return strncmp(text, prefix, strlen(prefix)) == 0;
}

static void test_get(void) {
    size_t length = exchange("GET " HELLO_PATH " HTTP/1.1\r\nHost: localhost\r\n\r\n");

    CHECK(starts_with(response, "HTTP/1.1 200 OK\r\n"));
    CHECK(strstr(response, "\r\nContent-Type: text/plain; charset=UTF-8\r\n") != NULL);
    CHECK(strstr(response, "\r\nContent-Length: 23\r\n") != NULL);
    CHECK(strstr(response, "\r\nServer: " SERVER_NAME "\r\n") != NULL);

    // The body comes right after the empty line that ends the head
    const char *body = strstr(response, "\r\n\r\n");
    CHECK(body != NULL);
    if (body != NULL) {
        CHECK_STR(body + 4, HELLO_BODY);
        CHECK_INT(length, (size_t)(body + 4 - response) + strlen(HELLO_BODY));
    }
}

// HEAD gets the head of GET, Content-Length included, and nothing after it
static void test_head(void) {
    char get_head[1024] = "";
    exchange("GET " HELLO_PATH " HTTP/1.1\r\n\r\n");
    const char *end = strstr(response, "\r\n\r\n");
    if (end != NULL && (size_t)(end + 4 - response) < sizeof(get_head)) {
        memcpy(get_head, response, (size_t)(end + 4 - response));
    }

    exchange("HEAD " HELLO_PATH " HTTP/1.1\r\n\r\n");
    CHECK(get_head[0] != '\0');
    CHECK_STR(response, get_head);
}

static void test_errors(void) {
    exchange("POST " HELLO_PATH " HTTP/1.1\r\nContent-Length: 0\r\n\r\n");
    CHECK(starts_with(response, "HTTP/1.1 405 Method Not Allowed\r\n"));
    CHECK(strstr(response, "\r\nAllow: GET, HEAD\r\n") != NULL);

    exchange("BREW /pot HTTP/1.1\r\n\r\n");
    CHECK(starts_with(response, "HTTP/1.1 501 Not Implemented\r\n"));

    exchange("HELLO\r\n\r\n");
    CHECK(starts_with(response, "HTTP/1.1 501 Not Implemented\r\n"));

    exchange("GET /tests/fixtures/site/sub HTTP/1.1\r\n\r\n");
    CHECK(starts_with(response, "HTTP/1.1 404 Not Found\r\n"));
}

// A client that connects and closes without a request gets no response
static void test_no_request(void) {
    CHECK_INT(exchange_bytes("", 0), 0);
}

// Builds "GET /." + slashes + HELLO_PATH, `length` bytes long. The kernel
// reads "./////tests/..." as "./tests/...", so the slashes only add length.
static size_t padded_request(char *request, size_t length) {
    const char *start = "GET /.";
    size_t slashes = length - strlen(start) - strlen(HELLO_PATH);
    strcpy(request, start);
    memset(request + strlen(start), '/', slashes);
    strcpy(request + strlen(start) + slashes, HELLO_PATH);
    return strlen(request);
}

// The server reads REQUEST_MAX_BYTES bytes, the last one included. One byte
// more is cut: the path ends in "hello.tx", which doesn't exist.
static void test_request_size_limit(void) {
    static char request[REQUEST_MAX_BYTES + 2];

    size_t length = padded_request(request, REQUEST_MAX_BYTES);
    CHECK_INT(length, REQUEST_MAX_BYTES);
    exchange_bytes(request, length);
    CHECK(starts_with(response, "HTTP/1.1 200 OK\r\n"));

    length = padded_request(request, REQUEST_MAX_BYTES + 1);
    exchange_bytes(request, length);
    CHECK(starts_with(response, "HTTP/1.1 404 Not Found\r\n"));
}

int main(void) {
    test_get();
    test_head();
    test_errors();
    test_no_request();
    test_request_size_limit();
    return TEST_REPORT();
}
