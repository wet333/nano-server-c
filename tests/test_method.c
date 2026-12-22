// Tests for http/method.c: method names to HttpMethod and back

#include "http/method.h"
#include "test.h"

int main(void) {
    // Every known method, in the order of the enum
    static const char *const NAMES[] = { "GET", "POST", "PUT", "DELETE", "PATCH", "HEAD", "OPTIONS" };
    CHECK_INT(sizeof(NAMES) / sizeof(NAMES[0]), HTTP_METHOD_UNKNOWN);
    for (HttpMethod method = 0; method < HTTP_METHOD_UNKNOWN; method++) {
        CHECK_INT(http_method_parse(NAMES[method], strlen(NAMES[method])), method);
        CHECK_STR(http_method_name(method), NAMES[method]);
    }
    CHECK_INT(HTTP_METHOD_GET, 0);
    CHECK_INT(HTTP_METHOD_HEAD, 5);

    // Only the first `length` characters count, and all of them must match
    CHECK_INT(http_method_parse("GET /index.html", 3), HTTP_METHOD_GET);
    CHECK_INT(http_method_parse("GETX", 4), HTTP_METHOD_UNKNOWN);
    CHECK_INT(http_method_parse("GE", 2), HTTP_METHOD_UNKNOWN);
    CHECK_INT(http_method_parse("GET", 0), HTTP_METHOD_UNKNOWN);

    CHECK_INT(http_method_parse("get", 3), HTTP_METHOD_UNKNOWN); // case-sensitive
    CHECK_INT(http_method_parse("BREW", 4), HTTP_METHOD_UNKNOWN);
    CHECK_STR(http_method_name(HTTP_METHOD_UNKNOWN), "UNKNOWN");
    return TEST_REPORT();
}
