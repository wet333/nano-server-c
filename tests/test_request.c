// Tests for http/request.c: the request line parser. It only reads memory,
// so each test is a string in and a struct out.

#include "http/request.h"
#include "test.h"

static const struct {
    const char *raw;
    HttpMethod method;
    const char *path;
} CASES[] = {
    // Every row of the "Parsing results" table in Docs.md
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
    { "GET /no-version.txt\r\nHost: x\r\n",                   HTTP_METHOD_GET,     "no-version.txt"    },
    { "GET  /two-spaces HTTP/1.1\r\n",                        HTTP_METHOD_GET,     ""                  }, // the path is empty
    { "HELLO\r\nGET /index.html HTTP/1.1\r\n",                HTTP_METHOD_UNKNOWN, ""                  }, // only the first line counts
    { "\r\nGET /index.html HTTP/1.1\r\n",                     HTTP_METHOD_UNKNOWN, ""                  }, // empty first line
    { "",                                                     HTTP_METHOD_UNKNOWN, ""                  },
};

int main(void) {
    for (size_t i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++) {
        HttpRequest request = http_request_parse(CASES[i].raw);
        CHECK_INT(request.method, CASES[i].method);
        CHECK_STR(request.path, CASES[i].path);
    }

    // HTTP_PATH_MAX counts the '\0': a path one byte shorter fits, and one of
    // HTTP_PATH_MAX bytes is left empty
    static char raw[HTTP_PATH_MAX + 16] = "GET /";
    memset(raw + 5, 'a', HTTP_PATH_MAX - 1);
    CHECK_INT(strlen(http_request_parse(raw).path), HTTP_PATH_MAX - 1);
    strcat(raw, "a");
    HttpRequest request = http_request_parse(raw);
    CHECK_INT(request.method, HTTP_METHOD_GET);
    CHECK_STR(request.path, "");
    return TEST_REPORT();
}
