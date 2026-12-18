// Tests for http/status.c: the reason phrase of each status code

#include "http/status.h"
#include "test.h"

static void test_reasons(void) {
    CHECK_STR(http_status_reason(HTTP_STATUS_OK), "OK");
    CHECK_STR(http_status_reason(HTTP_STATUS_CREATED), "Created");
    CHECK_STR(http_status_reason(HTTP_STATUS_BAD_REQUEST), "Bad Request");
    CHECK_STR(http_status_reason(HTTP_STATUS_UNAUTHORIZED), "Unauthorized");
    CHECK_STR(http_status_reason(HTTP_STATUS_FORBIDDEN), "Forbidden");
    CHECK_STR(http_status_reason(HTTP_STATUS_NOT_FOUND), "Not Found");
    CHECK_STR(http_status_reason(HTTP_STATUS_METHOD_NOT_ALLOWED), "Method Not Allowed");
    CHECK_STR(http_status_reason(HTTP_STATUS_INTERNAL_ERROR), "Internal Server Error");
    CHECK_STR(http_status_reason(HTTP_STATUS_NOT_IMPLEMENTED), "Not Implemented");
}

// The enum values are the numbers that go on the status line
static void test_codes(void) {
    CHECK_INT(HTTP_STATUS_OK, 200);
    CHECK_INT(HTTP_STATUS_NOT_FOUND, 404);
    CHECK_INT(HTTP_STATUS_METHOD_NOT_ALLOWED, 405);
    CHECK_INT(HTTP_STATUS_NOT_IMPLEMENTED, 501);
}

// A number outside the enum, which a cast could produce
static void test_unknown(void) {
    CHECK_STR(http_status_reason((HttpStatus)299), "Unknown");
}

int main(void) {
    test_reasons();
    test_codes();
    test_unknown();
    return TEST_REPORT();
}
