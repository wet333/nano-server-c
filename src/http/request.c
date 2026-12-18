#include "http/request.h"

#include <string.h>

// Copies the path at the start of `text` into `path`: without its leading '/',
// up to the next space (the one before the HTTP version) or the end of `text`.
// Leaves `path` unchanged if it doesn't fit.
static void parse_path(const char *text, size_t length, char *path, size_t path_size) {
    if (length > 0 && text[0] == '/') {
        text++;
        length--;
    }

    const char *path_end = memchr(text, ' ', length);
    size_t path_length = (path_end != NULL) ? (size_t)(path_end - text) : length;

    if (path_length < path_size) {
        memcpy(path, text, path_length);
        path[path_length] = '\0';
    }
}

void http_request_parse(const char *raw, HttpRequest *request) {
    request->method = HTTP_METHOD_UNKNOWN;
    request->path[0] = '\0';

    // The request line ends at the first "\r\n" (or a bare "\n")
    const char *line = raw;
    size_t line_length = strcspn(raw, "\r\n");

    // "GET /index.html HTTP/1.1"
    //     ^ the first space separates the method from the rest
    const char *space = memchr(line, ' ', line_length);
    if (space == NULL) {
        return; // malformed: no method, no path
    }

    size_t method_length = (size_t)(space - line);
    request->method = http_method_parse(line, method_length);

    const char *rest = space + 1;
    size_t rest_length = line_length - method_length - 1;
    parse_path(rest, rest_length, request->path, sizeof(request->path));
}
