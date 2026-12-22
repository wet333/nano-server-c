// Tests for http/status.c: the number and the reason phrase of each status

#include "http/status.h"
#include "test.h"

int main(void) {
    CHECK_STR(http_status_reason(HTTP_STATUS_OK), "OK");
    CHECK_STR(http_status_reason(HTTP_STATUS_CREATED), "Created");
    CHECK_STR(http_status_reason(HTTP_STATUS_BAD_REQUEST), "Bad Request");
    CHECK_STR(http_status_reason(HTTP_STATUS_UNAUTHORIZED), "Unauthorized");
    CHECK_STR(http_status_reason(HTTP_STATUS_FORBIDDEN), "Forbidden");
    CHECK_STR(http_status_reason(HTTP_STATUS_NOT_FOUND), "Not Found");
    CHECK_STR(http_status_reason(HTTP_STATUS_METHOD_NOT_ALLOWED), "Method Not Allowed");
    CHECK_STR(http_status_reason(HTTP_STATUS_INTERNAL_ERROR), "Internal Server Error");
    CHECK_STR(http_status_reason(HTTP_STATUS_NOT_IMPLEMENTED), "Not Implemented");
    CHECK_STR(http_status_reason((HttpStatus)299), "Unknown"); // outside the enum

    // The enum values are the numbers that go on the status line
    CHECK_INT(HTTP_STATUS_OK, 200);
    CHECK_INT(HTTP_STATUS_NOT_FOUND, 404);
    CHECK_INT(HTTP_STATUS_METHOD_NOT_ALLOWED, 405);
    CHECK_INT(HTTP_STATUS_NOT_IMPLEMENTED, 501);
    return TEST_REPORT();
}
