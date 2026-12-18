#ifndef HTTP_REQUEST_H
#define HTTP_REQUEST_H

#include "config.h"
#include "http/method.h"

typedef struct {
    HttpMethod method;

    // Requested path without its leading '/', such as "pages/status.html".
    // Empty for "GET /" and for a malformed request line.
    char path[BUFFER_SIZE];
} HttpRequest;

// Reads the request line, the first line of `raw`, such as
// "GET /index.html HTTP/1.1". The headers and the body are ignored.
// A line without a space is malformed: it gives HTTP_METHOD_UNKNOWN and an
// empty path. This function only reads memory: it does no I/O.
void http_request_parse(const char *raw, HttpRequest *request);

#endif
