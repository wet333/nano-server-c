#include "http/response.h"

#include <string.h>

HttpResponse http_response_text(HttpStatus status, const char *content_type, const char *text) {
    return (HttpResponse){
        .status = status, .content_type = content_type, .content_length = strlen(text), .text = text,
    };
}

void http_response_add_header(HttpResponse *response, const char *name, const char *value) {
    size_t used = strlen(response->headers);
    size_t space_left = sizeof(response->headers) - used;
    int length = snprintf(response->headers + used, space_left, "%s: %s\r\n", name, value);

    // snprintf() returns the length it needed, which can be more than it wrote
    if (length < 0 || (size_t)length >= space_left) {
        response->headers[used] = '\0'; // remove the half-written header
    }
}

size_t http_response_write_head(const HttpResponse *response, const char *server_name,
                                char *buffer, size_t size) {
    int length = snprintf(buffer, size,
                          "HTTP/1.1 %d %s\r\n"
                          "Content-Type: %s\r\n"
                          "Content-Length: %zu\r\n"
                          "Connection: close\r\n"
                          "Server: %s\r\n"
                          "%s" // custom headers
                          "\r\n",
                          (int)response->status, http_status_reason(response->status),
                          response->content_type, response->content_length, server_name,
                          response->headers);

    return (length < 0 || (size_t)length >= size) ? 0 : (size_t)length;
}
