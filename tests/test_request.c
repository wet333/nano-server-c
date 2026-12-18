// Tests for http/request.c: the request line parser. It only reads memory,
// so each test is a string in and a struct out.

#include <string.h>

#include "http/request.h"
#include "test.h"

// Every row of the "Parsing results" table in Docs.md, and a few more
static const struct {
    const char *raw;
    HttpMethod method;
    const char *path;
} CASES[] = {
    { "GET /index.html HTTP/1.1\r\nHost: localhost\r\n\r\n", HTTP_METHOD_GET,     "index.html"        },
    { "GET /pages/status.html HTTP/1.1\r\n",                  HTTP_METHOD_GET,     "pages/status.html" },
    { "POST /index.html HTTP/1.1\r\n",                        HTTP_METHOD_POST,    "index.html"        },
    { "DELETE /index.html HTTP/1.1\r\n",                      HTTP_METHOD_DELETE,  "index.html"        },
    { "get /index.html HTTP/1.1\r\n",                         HTTP_METHOD_UNKNOWN, "index.html"        }, // case-sensitive
    { "GET / HTTP/1.1\r\n",                                   HTTP_METHOD_GET,     ""                  },
    { "GET /index.html?v=1 HTTP/1.1\r\n",                     HTTP_METHOD_GET,     "index.html?v=1"    }, // query kept
    { "GET //etc/passwd HTTP/1.1\r\n",                        HTTP_METHOD_GET,     "/etc/passwd"       }, // one '/' removed
    { "GET index.html HTTP/1.1\r\n",                          HTTP_METHOD_GET,     "index.html"        }, // no '/' to remove
    { "GET /notes.txt",                                       HTTP_METHOD_GET,     "notes.txt"         }, // no version
    { "GET ",                                                 HTTP_METHOD_GET,     ""                  },
    { "HELLO",                                                HTTP_METHOD_UNKNOWN, ""                  }, // no space
    // Not in the table
    { "HEAD /a.txt HTTP/1.1\r\n",                             HTTP_METHOD_HEAD,    "a.txt"             },
    { "OPTIONS /a.txt HTTP/1.1\r\n",                          HTTP_METHOD_OPTIONS, "a.txt"             },
    { "BREW /pot HTTP/1.1\r\n",                               HTTP_METHOD_UNKNOWN, "pot"               },
    { "GET /bare-newline.txt HTTP/1.1\nHost: x\n\n",          HTTP_METHOD_GET,     "bare-newline.txt"  },
    { "GET  /two-spaces HTTP/1.1\r\n",                        HTTP_METHOD_GET,     ""                  }, // the path is empty
    { "\r\nGET /index.html HTTP/1.1\r\n",                     HTTP_METHOD_UNKNOWN, ""                  }, // empty first line
    { "",                                                     HTTP_METHOD_UNKNOWN, ""                  },
};

static void test_cases(void) {
    for (size_t i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++) {
        HttpRequest request;
        http_request_parse(CASES[i].raw, &request);
        CHECK_INT(request.method, CASES[i].method);
        CHECK_STR(request.path, CASES[i].path);
    }
}

// Only the first line counts: a path in the headers is never read
static void test_headers_are_ignored(void) {
    HttpRequest request;
    http_request_parse("HELLO\r\nGET /index.html HTTP/1.1\r\n", &request);
    CHECK_INT(request.method, HTTP_METHOD_UNKNOWN);
    CHECK_STR(request.path, "");
}

// Builds "GET /" followed by `length` times 'a', and parses it
static void parse_long_path(size_t length, HttpRequest *request) {
    static char raw[HTTP_PATH_MAX + 16];
    memcpy(raw, "GET /", 5);
    memset(raw + 5, 'a', length);
    raw[5 + length] = '\0';
    http_request_parse(raw, request);
}

// HTTP_PATH_MAX counts the '\0': a path of HTTP_PATH_MAX - 1 bytes fits,
// one byte more is left empty
static void test_path_limit(void) {
    HttpRequest request;

    parse_long_path(HTTP_PATH_MAX - 1, &request);
    CHECK_INT(request.method, HTTP_METHOD_GET);
    CHECK_INT(strlen(request.path), HTTP_PATH_MAX - 1);

    parse_long_path(HTTP_PATH_MAX, &request);
    CHECK_INT(request.method, HTTP_METHOD_GET);
    CHECK_STR(request.path, "");
}

int main(void) {
    test_cases();
    test_headers_are_ignored();
    test_path_limit();
    return TEST_REPORT();
}
