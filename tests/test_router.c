// Tests for server/router.c: which method and path get which answer. File
// paths are relative to the project root, where `make test` runs.

#include "server/router.h"
#include "test.h"

#define HELLO "tests/fixtures/site/hello.txt"

// Checks an answer without a file, and its custom headers
static void check_error(HttpMethod method, const char *path, HttpStatus status, const char *text, const char *headers) {
    HttpRequest request = { .method = method };
    strcpy(request.path, path);
    HttpResponse response = router_handle(&request);

    CHECK_INT(response.status, status);
    CHECK_STR(response.content_type, "application/json");
    CHECK_STR(response.text, text);
    CHECK_STR(response.headers, headers);
}

int main(void) {
    // GET and HEAD get the same response: connection.c drops the body of HEAD
    HttpMethod served[] = { HTTP_METHOD_GET, HTTP_METHOD_HEAD };
    for (size_t i = 0; i < 2; i++) {
        HttpRequest request = { .method = served[i], .path = HELLO };
        HttpResponse response = router_handle(&request);
        CHECK_INT(response.status, HTTP_STATUS_OK);
        CHECK_INT(response.content_length, 23);
        CHECK(response.file != NULL);
        if (response.file != NULL) {
            fclose(response.file);
        }
    }

    // The 404 comes from the handler, so it has the handler's body
    check_error(HTTP_METHOD_GET, "tests/fixtures/site/missing.txt", HTTP_STATUS_NOT_FOUND,
                "{\"Error 404\": \"File Not found.\"}", "");

    // A known method without a route: 405, with the Allow header HTTP requires.
    // OPTIONS should list the methods instead: a known issue in Docs.md.
    HttpMethod refused[] = {
        HTTP_METHOD_POST, HTTP_METHOD_PUT, HTTP_METHOD_DELETE, HTTP_METHOD_PATCH, HTTP_METHOD_OPTIONS,
    };
    for (size_t i = 0; i < sizeof(refused) / sizeof(refused[0]); i++) {
        check_error(refused[i], HELLO, HTTP_STATUS_METHOD_NOT_ALLOWED,
                    "{\"Error 405\": \"Method Not Allowed.\"}", "Allow: GET, HEAD\r\n");
    }

    // An unknown method, and a malformed request line, which should be 400: a
    // known issue in Docs.md
    check_error(HTTP_METHOD_UNKNOWN, HELLO, HTTP_STATUS_NOT_IMPLEMENTED,
                "{\"Error 501\": \"Method Not Implemented.\"}", "");
    check_error(HTTP_METHOD_UNKNOWN, "", HTTP_STATUS_NOT_IMPLEMENTED,
                "{\"Error 501\": \"Method Not Implemented.\"}", "");
    return TEST_REPORT();
}
