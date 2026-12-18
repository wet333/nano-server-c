// Tests for http/response.c: building a response and writing its head.
// Nothing here touches a socket: the head is written into a buffer.

#include <stdio.h>
#include <string.h>

#include "http/response.h"
#include "test.h"

// The example in Docs.md, "Example: building a response"
static const char HELLO_HEAD[] =
    "HTTP/1.1 200 OK\r\n"
    "Content-Type: text/plain; charset=UTF-8\r\n"
    "Content-Length: 25\r\n"
    "Connection: close\r\n"
    "Server: AWetServerV1.0\r\n"
    "Cache-Control: no-store\r\n"
    "\r\n";

static void hello_response(HttpResponse *response) {
    http_response_init(response, HTTP_STATUS_OK, MIME_TEXT_PLAIN);
    http_response_add_header(response, "Cache-Control", "no-store");
    http_response_set_text(response, "Hello from Nano Server C\n");
}

static void test_init(void) {
    HttpResponse response;
    http_response_init(&response, HTTP_STATUS_NOT_FOUND, MIME_APPLICATION_JSON);
    CHECK_INT(response.status, HTTP_STATUS_NOT_FOUND);
    CHECK_INT(response.content_type, MIME_APPLICATION_JSON);
    CHECK_INT(response.content_length, 0);
    CHECK_INT(response.header_count, 0);
    CHECK_INT(response.body.kind, HTTP_BODY_NONE);
}

static void test_text_body(void) {
    HttpResponse response;
    hello_response(&response);
    CHECK_INT(response.body.kind, HTTP_BODY_TEXT);
    CHECK_INT(response.content_length, 25);
    CHECK_STR(response.body.text, "Hello from Nano Server C\n");
}

static void test_head_bytes(void) {
    HttpResponse response;
    hello_response(&response);

    char head[256];
    size_t length = http_response_write_head(&response, "AWetServerV1.0", head, sizeof(head));
    CHECK_INT(length, strlen(HELLO_HEAD));
    CHECK_STR(head, HELLO_HEAD);
}

// The server name is a parameter, not a constant of http/
static void test_server_name(void) {
    HttpResponse response;
    http_response_init(&response, HTTP_STATUS_OK, MIME_TEXT_HTML);

    char head[256];
    http_response_write_head(&response, "TestServer/2.0", head, sizeof(head));
    CHECK(strstr(head, "\r\nServer: TestServer/2.0\r\n") != NULL);
}

// The 404 of static_files.c: Docs.md says its head is 121 bytes
static void test_not_found_head(void) {
    HttpResponse response;
    http_response_init(&response, HTTP_STATUS_NOT_FOUND, MIME_APPLICATION_JSON);
    http_response_set_text(&response, "{\"Error 404\": \"File Not found.\"}");
    CHECK_INT(response.content_length, 32);

    char head[256];
    CHECK_INT(http_response_write_head(&response, "AWetServerV1.0", head, sizeof(head)), 121);
}

// vsnprintf() always ends the text with '\0', so the buffer needs one byte
// more than the head itself
static void test_head_buffer_size(void) {
    HttpResponse response;
    hello_response(&response);
    size_t head_length = strlen(HELLO_HEAD);

    char head[256];
    CHECK_INT(http_response_write_head(&response, "AWetServerV1.0", head, head_length + 1), head_length);
    CHECK_INT(http_response_write_head(&response, "AWetServerV1.0", head, head_length), 0);
    CHECK_INT(http_response_write_head(&response, "AWetServerV1.0", head, 10), 0);
}

// Custom headers keep their order, and the ones after the limit are dropped
static void test_header_limit(void) {
    HttpResponse response;
    http_response_init(&response, HTTP_STATUS_OK, MIME_TEXT_PLAIN);

    for (int i = 0; i < HTTP_RESPONSE_MAX_HEADERS + 5; i++) {
        http_response_add_header(&response, "X-Number", (i == 0) ? "first" : "more");
    }
    CHECK_INT(response.header_count, HTTP_RESPONSE_MAX_HEADERS);
    CHECK_STR(response.headers[0].value, "first");
}

// The response owns a file body: release closes it, and a second release
// does nothing
static void test_file_body(void) {
    FILE *file = tmpfile();
    CHECK(file != NULL);
    if (file == NULL) {
        return;
    }
    fputs("twelve bytes", file);
    rewind(file);

    HttpResponse response;
    http_response_init(&response, HTTP_STATUS_OK, MIME_TEXT_PLAIN);
    http_response_set_file(&response, file, 12);
    CHECK_INT(response.body.kind, HTTP_BODY_FILE);
    CHECK_INT(response.content_length, 12);

    char head[256];
    http_response_write_head(&response, "AWetServerV1.0", head, sizeof(head));
    CHECK(strstr(head, "\r\nContent-Length: 12\r\n") != NULL);

    http_response_release(&response);
    CHECK(response.body.file == NULL);
    CHECK_INT(response.body.kind, HTTP_BODY_NONE);

    http_response_release(&response);
    CHECK_INT(response.body.kind, HTTP_BODY_NONE);
}

int main(void) {
    test_init();
    test_text_body();
    test_head_bytes();
    test_server_name();
    test_not_found_head();
    test_head_buffer_size();
    test_header_limit();
    test_file_body();
    return TEST_REPORT();
}
