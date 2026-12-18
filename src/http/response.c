#include "http/response.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "net/socket_io.h"

// A buffer that text is appended to. Once something doesn't fit, `overflow`
// stays true and later appends do nothing.
typedef struct {
    char *data;
    size_t size;
    size_t length;
    bool overflow;
} TextBuffer;

__attribute__((format(printf, 2, 3)))
static void text_append(TextBuffer *text, const char *format, ...) {
    if (text->overflow) {
        return;
    }

    size_t space_left = text->size - text->length;

    va_list args;
    va_start(args, format);
    int written = vsnprintf(text->data + text->length, space_left, format, args);
    va_end(args);

    // vsnprintf() returns the length it needed, which can be more than it wrote
    if (written < 0 || (size_t)written >= space_left) {
        text->overflow = true;
        return;
    }

    text->length += (size_t)written;
}

void http_response_init(HttpResponse *response, HttpStatus status, MimeType content_type) {
    response->status = status;
    response->content_type = content_type;
    response->content_length = 0;
    response->header_count = 0;
    response->body = NULL;
}

void http_response_add_header(HttpResponse *response, const char *name, const char *value) {
    if (response->header_count >= RESPONSE_MAX_HEADERS) {
        return;
    }

    response->headers[response->header_count].name = name;
    response->headers[response->header_count].value = value;
    response->header_count++;
}

void http_response_set_body(HttpResponse *response, const char *body) {
    response->body = body;
    response->content_length = (body != NULL) ? strlen(body) : 0;
}

void http_response_set_content_length(HttpResponse *response, size_t length) {
    response->content_length = length;
}

size_t http_response_write_head(const HttpResponse *response, char *buffer, size_t size) {
    TextBuffer head = { .data = buffer, .size = size, .length = 0, .overflow = false };

    // Status line
    text_append(&head, "HTTP/1.1 %d %s\r\n", (int)response->status, http_status_reason(response->status));

    // Headers that every response has
    text_append(&head, "Content-Type: %s\r\n", mime_type_string(response->content_type));
    text_append(&head, "Content-Length: %zu\r\n", response->content_length);
    text_append(&head, "Connection: close\r\n");
    text_append(&head, "Server: %s\r\n", SERVER_NAME);

    // Custom headers
    for (size_t i = 0; i < response->header_count; i++) {
        text_append(&head, "%s: %s\r\n", response->headers[i].name, response->headers[i].value);
    }

    // An empty line ends the head
    text_append(&head, "\r\n");

    return head.overflow ? 0 : head.length;
}

int http_response_send(int socket_fd, const HttpResponse *response) {
    char head[BUFFER_SIZE];
    size_t head_length = http_response_write_head(response, head, sizeof(head));

    if (head_length == 0) {
        fprintf(stderr, "Response head doesn't fit in %zu bytes\n", sizeof(head));
        return -1;
    }

    if (socket_send_all(socket_fd, head, head_length) != 0) {
        return -1;
    }

    if (response->body != NULL) {
        return socket_send_all(socket_fd, response->body, response->content_length);
    }

    return 0;
}
