#pragma once

#include "http/method.h"

// Size of HttpRequest.path, '\0' included
#define HTTP_PATH_MAX 4096

typedef struct {
    HttpMethod method;
    char path[HTTP_PATH_MAX]; // without its leading '/', such as "samples/info.json"
} HttpRequest;

// Reads the request line, the first line of `raw`, such as
// "GET /index.html HTTP/1.1". The rest is ignored. A line without a space is
// malformed: it gives HTTP_METHOD_UNKNOWN and an empty path. The path is also
// left empty when it doesn't fit.
HttpRequest http_request_parse(const char *raw);
