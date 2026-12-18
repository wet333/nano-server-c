// Tests for http/method.c: method names to HttpMethod and back

#include <string.h>

#include "http/method.h"
#include "test.h"

// Every known method: the name gives the value, and the value gives the name
static void test_round_trip(void) {
    static const struct {
        const char *name;
        HttpMethod method;
    } METHODS[] = {
        { "GET",     HTTP_METHOD_GET     },
        { "POST",    HTTP_METHOD_POST    },
        { "PUT",     HTTP_METHOD_PUT     },
        { "DELETE",  HTTP_METHOD_DELETE  },
        { "PATCH",   HTTP_METHOD_PATCH   },
        { "HEAD",    HTTP_METHOD_HEAD    },
        { "OPTIONS", HTTP_METHOD_OPTIONS },
    };

    for (size_t i = 0; i < sizeof(METHODS) / sizeof(METHODS[0]); i++) {
        const char *name = METHODS[i].name;
        CHECK_INT(http_method_parse(name, strlen(name)), METHODS[i].method);
        CHECK_STR(http_method_name(METHODS[i].method), name);
    }

    // The router loops over every value before HTTP_METHOD_UNKNOWN: the
    // table above must cover all of them
    CHECK_INT(sizeof(METHODS) / sizeof(METHODS[0]), HTTP_METHOD_UNKNOWN);
}

// Only the first `length` characters count, and all of them must match
static void test_length(void) {
    CHECK_INT(http_method_parse("GET /index.html", 3), HTTP_METHOD_GET);
    CHECK_INT(http_method_parse("GETX", 4), HTTP_METHOD_UNKNOWN);
    CHECK_INT(http_method_parse("GE", 2), HTTP_METHOD_UNKNOWN);
    CHECK_INT(http_method_parse("GET", 0), HTTP_METHOD_UNKNOWN);
}

static void test_unknown(void) {
    CHECK_INT(http_method_parse("get", 3), HTTP_METHOD_UNKNOWN); // case-sensitive
    CHECK_INT(http_method_parse("BREW", 4), HTTP_METHOD_UNKNOWN);
    CHECK_STR(http_method_name(HTTP_METHOD_UNKNOWN), "UNKNOWN");
}

int main(void) {
    test_round_trip();
    test_length();
    test_unknown();
    return TEST_REPORT();
}
