// Tests for server/router.c: which method and path get which answer.
// GET and HEAD go to static_files_handle() with DOCUMENT_ROOT ("."), so file
// paths are relative to the project root, where `make test` runs.

#include <string.h>

#include "server/router.h"
#include "test.h"

#define HELLO "tests/fixtures/site/hello.txt"

static void route(HttpMethod method, const char *path, HttpResponse *response) {
    HttpRequest request = { .method = method };
    strcpy(request.path, path);
    router_handle(&request, response);
}

// Returns the value of the custom header `name`, or NULL
static const char *find_header(const HttpResponse *response, const char *name) {
    for (size_t i = 0; i < response->header_count; i++) {
        if (strcmp(response->headers[i].name, name) == 0) {
            return response->headers[i].value;
        }
    }
    return NULL;
}

// GET and HEAD reach the file handler, and get the same response. The router
// doesn't drop the body of HEAD: connection.c does, when it sends.
static void test_get_and_head(void) {
    HttpMethod methods[] = { HTTP_METHOD_GET, HTTP_METHOD_HEAD };

    for (size_t i = 0; i < 2; i++) {
        HttpResponse response;
        route(methods[i], HELLO, &response);
        CHECK_INT(response.status, HTTP_STATUS_OK);
        CHECK_INT(response.body.kind, HTTP_BODY_FILE);
        CHECK_INT(response.content_length, 23);
        http_response_release(&response);
    }
}

// The 404 comes from the handler, so it has the handler's body
static void test_missing_file(void) {
    HttpResponse response;
    route(HTTP_METHOD_GET, "tests/fixtures/site/missing.txt", &response);
    CHECK_INT(response.status, HTTP_STATUS_NOT_FOUND);
    CHECK_STR(response.body.text, "{\"Error 404\": \"File Not found.\"}");
    http_response_release(&response);
}

// A known method without a route: 405, with the Allow header HTTP requires
static void test_not_allowed(void) {
    HttpMethod methods[] = {
        HTTP_METHOD_POST, HTTP_METHOD_PUT, HTTP_METHOD_DELETE, HTTP_METHOD_PATCH,
        HTTP_METHOD_OPTIONS, // should list the methods with 200 or 204: a known issue in Docs.md
    };

    for (size_t i = 0; i < sizeof(methods) / sizeof(methods[0]); i++) {
        HttpResponse response;
        route(methods[i], HELLO, &response);
        CHECK_INT(response.status, HTTP_STATUS_METHOD_NOT_ALLOWED);
        CHECK_STR(find_header(&response, "Allow"), "GET, HEAD");
        CHECK_INT(response.content_type, MIME_APPLICATION_JSON);
        CHECK_STR(response.body.text, "{\"Error 405\": \"Method Not Allowed.\"}");
        http_response_release(&response);
    }
}

// A method the server doesn't know, and a malformed request line, which the
// parser also leaves UNKNOWN (it should be 400: a known issue in Docs.md)
static void test_not_implemented(void) {
    const char *paths[] = { HELLO, "" };

    for (size_t i = 0; i < 2; i++) {
        HttpResponse response;
        route(HTTP_METHOD_UNKNOWN, paths[i], &response);
        CHECK_INT(response.status, HTTP_STATUS_NOT_IMPLEMENTED);
        CHECK_INT(response.header_count, 0);
        CHECK_STR(response.body.text, "{\"Error 501\": \"Method Not Implemented.\"}");
        http_response_release(&response);
    }
}

int main(void) {
    test_get_and_head();
    test_missing_file();
    test_not_allowed();
    test_not_implemented();
    return TEST_REPORT();
}
