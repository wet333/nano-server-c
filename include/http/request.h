#ifndef HTTP_REQUEST_H
#define HTTP_REQUEST_H

#include "http/method.h"

// Size of HttpRequest.path, '\0' included. 4096 is PATH_MAX on Linux: open()
// rejects longer paths anyway.
#define HTTP_PATH_MAX 4096

typedef struct {
    HttpMethod method;

    // Requested path without its leading '/', such as "pages/status.html".
    // Empty for "GET /", for a malformed request line and for a path that
    // doesn't fit.
    char path[HTTP_PATH_MAX];
} HttpRequest;

// Reads the request line, the first line of `raw`, such as
// "GET /index.html HTTP/1.1". The headers and the body are ignored.
// A line without a space is malformed: it gives HTTP_METHOD_UNKNOWN and an
// empty path. A path of HTTP_PATH_MAX bytes or more is left empty.
// This function only reads memory: it does no I/O.
void http_request_parse(const char *raw, HttpRequest *request);

#endif
