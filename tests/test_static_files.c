// Tests for handlers/static_files.c. The handler gets its folder as a
// parameter, so the tests serve tests/fixtures/site instead of bin/. Paths
// are relative to the project root, where `make test` runs.
//
// The handler logs why it answers 404, so this program prints log lines.
// `make test` shows them only when a check fails.

#include <stdio.h>
#include <string.h>

#include "handlers/static_files.h"
#include "test.h"

#define SITE "tests/fixtures/site"

static const char NOT_FOUND_BODY[] = "{\"Error 404\": \"File Not found.\"}";

// Serves `path` from `root` into `response`
static void serve(const char *root, const char *path, HttpResponse *response) {
    HttpRequest request = { .method = HTTP_METHOD_GET };
    snprintf(request.path, sizeof(request.path), "%s", path);
    static_files_handle(root, &request, response);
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

// Checks a 200 with the file as its body, then releases the response
static void check_file(const char *root, const char *path, MimeType type, const char *content) {
    HttpResponse response;
    serve(root, path, &response);

    CHECK_INT(response.status, HTTP_STATUS_OK);
    CHECK_INT(response.content_type, type);
    CHECK_INT(response.content_length, strlen(content));
    CHECK_INT(response.body.kind, HTTP_BODY_FILE);
    CHECK_STR(find_header(&response, "Server-Token"), "987654321");

    // The body is the open file, at its first byte
    char body[64] = "";
    if (response.body.file != NULL) {
        size_t length = fread(body, 1, sizeof(body) - 1, response.body.file);
        body[length] = '\0';
    }
    CHECK_STR(body, content);

    http_response_release(&response);
}

// Checks a 404 with the JSON body and no open file
static void check_not_found(const char *root, const char *path) {
    HttpResponse response;
    serve(root, path, &response);

    CHECK_INT(response.status, HTTP_STATUS_NOT_FOUND);
    CHECK_INT(response.content_type, MIME_APPLICATION_JSON);
    CHECK_INT(response.body.kind, HTTP_BODY_TEXT);
    CHECK_STR(response.body.text, NOT_FOUND_BODY);
    CHECK_INT(response.content_length, strlen(NOT_FOUND_BODY));
    CHECK_INT(response.header_count, 0);

    http_response_release(&response);
}

static void test_files(void) {
    check_file(SITE, "hello.txt", MIME_TEXT_PLAIN, "Hello from a test file\n");
    check_file(SITE, "page.html", MIME_TEXT_HTML, "<p>A test page</p>\n");
    check_file(SITE, "sub/data.json", MIME_APPLICATION_JSON, "{\"ok\": true}\n");
}

static void test_root(void) {
    check_file(SITE "/", "hello.txt", MIME_TEXT_PLAIN, "Hello from a test file\n"); // "site//hello.txt"
    check_file("tests/fixtures", "site/hello.txt", MIME_TEXT_PLAIN, "Hello from a test file\n");
    check_not_found("tests/fixtures/missing", "hello.txt");
    check_not_found("tests", "hello.txt"); // only inside the root
}

static void test_missing(void) {
    check_not_found(SITE, "missing.txt");
    check_not_found(SITE, "sub/missing.json");
    check_not_found(SITE, "hello.txt?v=1"); // the query string is part of the name
}

// fopen() opens directories: the handler must still answer 404
static void test_directories(void) {
    check_not_found(SITE, "sub");
    check_not_found(SITE, "sub/");
    check_not_found(SITE, ""); // "GET /": the root folder itself
}

// Blocked before the disk is touched, even when the file exists
static void test_blocked(void) {
    check_not_found(SITE, "../site/hello.txt");
    check_not_found(SITE, "sub/../hello.txt");
    check_not_found(SITE, "/etc/passwd");
    check_not_found(SITE, "a..b.txt"); // strict on purpose: harmless, but blocked
}

int main(void) {
    test_files();
    test_root();
    test_missing();
    test_directories();
    test_blocked();
    return TEST_REPORT();
}
