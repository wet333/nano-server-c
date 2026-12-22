#include "http/method.h"

#include <string.h>

static const char *const NAMES[] = {
    [HTTP_METHOD_GET]     = "GET",
    [HTTP_METHOD_POST]    = "POST",
    [HTTP_METHOD_PUT]     = "PUT",
    [HTTP_METHOD_DELETE]  = "DELETE",
    [HTTP_METHOD_PATCH]   = "PATCH",
    [HTTP_METHOD_HEAD]    = "HEAD",
    [HTTP_METHOD_OPTIONS] = "OPTIONS",
    [HTTP_METHOD_UNKNOWN] = "UNKNOWN",
};

HttpMethod http_method_parse(const char *name, size_t length) {
    HttpMethod method = 0;
    // Same length and same characters: "GETX" must not match "GET"
    while (method < HTTP_METHOD_UNKNOWN
           && (strlen(NAMES[method]) != length || strncmp(NAMES[method], name, length) != 0)) {
        method++;
    }
    return method;
}

const char *http_method_name(HttpMethod method) {
    return NAMES[method];
}
