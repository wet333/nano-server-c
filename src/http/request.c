#include "http/request.h"

#include <string.h>

HttpRequest http_request_parse(const char *raw) {
    HttpRequest request = { .method = HTTP_METHOD_UNKNOWN }; // and a path full of '\0'

    size_t method_length = strcspn(raw, " \r\n");
    if (raw[method_length] != ' ') {
        return request; // malformed: the line ends before any space
    }
    request.method = http_method_parse(raw, method_length);

    const char *path = raw + method_length + 1;
    if (*path == '/') {
        path++;
    }
    size_t path_length = strcspn(path, " \r\n");
    if (path_length < sizeof(request.path)) {
        memcpy(request.path, path, path_length);
    }
    return request;
}
