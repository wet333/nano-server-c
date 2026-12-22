#pragma once

#include <stddef.h>

typedef enum {
    HTTP_METHOD_GET,
    HTTP_METHOD_POST,
    HTTP_METHOD_PUT,
    HTTP_METHOD_DELETE,
    HTTP_METHOD_PATCH,
    HTTP_METHOD_HEAD,
    HTTP_METHOD_OPTIONS,
    HTTP_METHOD_UNKNOWN // keep it last: loops over the methods stop here
} HttpMethod;

// Converts the first `length` characters of `name` into a method. The
// comparison is case-sensitive, as HTTP requires.
HttpMethod http_method_parse(const char *name, size_t length);

// Returns the method's name, such as "GET", or "UNKNOWN".
const char *http_method_name(HttpMethod method);
