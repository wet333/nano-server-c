// Tests for handlers/static_files.c, on the small site in tests/fixtures/site.
// Paths are relative to the project root, where `make test` runs.

#include <limits.h>

#include "handlers/static_files.h"
#include "test.h"

#define SITE "tests/fixtures/site"

// Checks a 200 with the file as its body
static void check_file(const char *root, const char *path, const char *type, const char *content) {
    HttpResponse response = static_files_handle(root, path);
    CHECK_INT(response.status, HTTP_STATUS_OK);
    CHECK_STR(response.content_type, type);
    CHECK_INT(response.content_length, strlen(content));
    CHECK_STR(response.headers, "Server-Token: 987654321\r\n");
    CHECK(response.text == NULL);

    // The body is the open file, at its first byte
    char body[64] = "";
    if (response.file != NULL) {
        fread(body, 1, sizeof(body) - 1, response.file);
        fclose(response.file);
    }
    CHECK_STR(body, content);
}

// Checks a 404 with the JSON body and no open file
static void check_not_found(const char *root, const char *path) {
    static const char BODY[] = "{\"Error 404\": \"File Not found.\"}";
    HttpResponse response = static_files_handle(root, path);
    CHECK_INT(response.status, HTTP_STATUS_NOT_FOUND);
    CHECK_STR(response.content_type, "application/json");
    CHECK_INT(response.content_length, strlen(BODY));
    CHECK_STR(response.headers, "");
    CHECK_STR(response.text, BODY);
    CHECK(response.file == NULL);
}

int main(void) {
    check_file(SITE, "hello.txt", "text/plain; charset=UTF-8", "Hello from a test file\n");
    check_file(SITE, "page.html", "text/html; charset=UTF-8", "<p>A test page</p>\n");
    check_file(SITE, "sub/data.json", "application/json", "{\"ok\": true}\n");
    check_file(SITE "/", "hello.txt", "text/plain; charset=UTF-8", "Hello from a test file\n");
    check_file("tests/fixtures", "site/hello.txt", "text/plain; charset=UTF-8", "Hello from a test file\n");

    // Missing files, and files that exist but not in the root
    check_not_found("tests/fixtures/missing", "hello.txt");
    check_not_found("tests", "hello.txt");
    check_not_found(SITE, "missing.txt");
    check_not_found(SITE, "sub/missing.json");
    check_not_found(SITE, "hello.txt?v=1"); // the parser removes the query: here, '?' is part of the name

    // Directories, which fopen() opens
    check_not_found(SITE, "sub");
    check_not_found(SITE, "sub/");
    check_not_found(SITE, ""); // "GET /": the root folder itself

    // Blocked, even when the file exists
    check_not_found(SITE, "../site/hello.txt");
    check_not_found(SITE, "sub/../hello.txt");
    check_not_found(SITE, "/hello.txt"); // absolute
    check_not_found(SITE, "a..b.txt"); // strict on purpose: harmless, but blocked

    // Too long for the system: cut anywhere, "./////hello.txtxxx" must not
    // become the path of a file that exists
    static char path[2 * PATH_MAX];
    for (size_t cut = PATH_MAX - 2; cut <= PATH_MAX; cut++) {
        size_t name_start = cut - strlen(SITE "/" "hello.txt");
        memset(path, 'x', sizeof(path) - 1);
        memset(path, '/', name_start);
        path[0] = '.';
        memcpy(path + name_start, "hello.txt", strlen("hello.txt"));
        check_not_found(SITE, path);
    }
    return TEST_REPORT();
}
