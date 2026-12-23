#pragma once

#include "http/method.h"

// Size of HttpRequest.path and of HttpRequest.query, '\0' included
#define HTTP_PATH_MAX 4096

typedef struct {
    HttpMethod method;
    char path[HTTP_PATH_MAX];  // without its leading '/', such as "samples/info.json"
    char query[HTTP_PATH_MAX]; // the text after the first '?', such as "v=1&lang=es", or empty
} HttpRequest;

// Reads the request line, the first line of `raw`, such as
// "GET /index.html?v=1 HTTP/1.1". The rest is ignored. A line without a space
// is malformed: it gives HTTP_METHOD_UNKNOWN, an empty path and an empty query.
// The path or the query is also left empty when it doesn't fit. Neither is
// decoded: "%20" stays as it is.
HttpRequest http_request_parse(const char *raw);
