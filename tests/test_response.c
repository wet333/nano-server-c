// Tests for http/response.c: building a response and writing its head.
// Nothing here touches a socket: the head is written into a buffer.

#include "http/response.h"
#include "test.h"

static char head[2 * HTTP_RESPONSE_HEADERS_MAX];

// The example in Docs.md, "Example: building a response"
static void test_text_response(void) {
    static const char EXPECTED[] =
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/plain; charset=UTF-8\r\n"
        "Content-Length: 25\r\n"
        "Connection: close\r\n"
        "Server: TestServer/2.0\r\n"
        "Cache-Control: no-store\r\n"
        "X-Number: 2\r\n"
        "\r\n";
    size_t length = strlen(EXPECTED);

    HttpResponse response =
        http_response_text(HTTP_STATUS_OK, "text/plain; charset=UTF-8", "Hello from Nano Server C\n");
    CHECK_STR(response.headers, "");
    CHECK(response.file == NULL);
    CHECK_STR(response.text, "Hello from Nano Server C\n");

    http_response_add_header(&response, "Cache-Control", "no-store");
    http_response_add_header(&response, "X-Number", "2");
    CHECK_INT(http_response_write_head(&response, "TestServer/2.0", head, sizeof(head)), length);
    CHECK_STR(head, EXPECTED);

    // The buffer needs one byte more than the head, for the final '\0'
    CHECK_INT(http_response_write_head(&response, "TestServer/2.0", head, length + 1), length);
    CHECK_INT(http_response_write_head(&response, "TestServer/2.0", head, length), 0);
    CHECK_INT(http_response_write_head(&response, "TestServer/2.0", head, 10), 0);
}

// The 404 of static_files.c: Docs.md says its head is 121 bytes
static void test_not_found_head(void) {
    HttpResponse response =
        http_response_text(HTTP_STATUS_NOT_FOUND, "application/json", "{\"Error 404\": \"File Not found.\"}");
    CHECK_INT(response.content_length, 32);
    CHECK_INT(http_response_write_head(&response, "AWetServerV1.0", head, sizeof(head)), 121);
}

// Custom headers keep their order, and one that doesn't fit is dropped whole
static void test_header_limit(void) {
    HttpResponse response = { .status = HTTP_STATUS_OK, .content_type = "text/plain" };
    static char value[HTTP_RESPONSE_HEADERS_MAX];
    memset(value, 'x', sizeof(value) - 1);

    http_response_add_header(&response, "X-First", "1");
    http_response_add_header(&response, "X-Too-Long", value);
    CHECK_STR(response.headers, "X-First: 1\r\n");

    // "X-First: 1\r\n" and "X: \r\n" are 17 bytes, and the '\0' takes one more
    value[HTTP_RESPONSE_HEADERS_MAX - 18] = '\0';
    http_response_add_header(&response, "X", value);
    CHECK_INT(strlen(response.headers), HTTP_RESPONSE_HEADERS_MAX - 1);
    http_response_add_header(&response, "Y", "");
    CHECK_INT(strlen(response.headers), HTTP_RESPONSE_HEADERS_MAX - 1);
}

int main(void) {
    test_text_response();
    test_not_found_head();
    test_header_limit();
    return TEST_REPORT();
}
