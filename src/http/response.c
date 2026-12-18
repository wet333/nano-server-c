#include "http/response.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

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
    response->body = (HttpBody){ .kind = HTTP_BODY_NONE, .text = NULL, .file = NULL };
}

void http_response_add_header(HttpResponse *response, const char *name, const char *value) {
    if (response->header_count >= HTTP_RESPONSE_MAX_HEADERS) {
        return;
    }

    response->headers[response->header_count].name = name;
    response->headers[response->header_count].value = value;
    response->header_count++;
}

void http_response_set_text(HttpResponse *response, const char *text) {
    response->body.kind = HTTP_BODY_TEXT;
    response->body.text = text;
    response->content_length = strlen(text);
}

void http_response_set_file(HttpResponse *response, FILE *file, size_t size) {
    response->body.kind = HTTP_BODY_FILE;
    response->body.file = file;
    response->content_length = size;
}

size_t http_response_write_head(const HttpResponse *response, const char *server_name,
                                char *buffer, size_t size) {
    TextBuffer head = { .data = buffer, .size = size, .length = 0, .overflow = false };

    // Status line
    text_append(&head, "HTTP/1.1 %d %s\r\n", (int)response->status, http_status_reason(response->status));

    // Headers that every response has
    text_append(&head, "Content-Type: %s\r\n", mime_type_string(response->content_type));
    text_append(&head, "Content-Length: %zu\r\n", response->content_length);
    text_append(&head, "Connection: close\r\n");
    text_append(&head, "Server: %s\r\n", server_name);

    // Custom headers
    for (size_t i = 0; i < response->header_count; i++) {
        text_append(&head, "%s: %s\r\n", response->headers[i].name, response->headers[i].value);
    }

    // An empty line ends the head
    text_append(&head, "\r\n");

    return head.overflow ? 0 : head.length;
}

void http_response_release(HttpResponse *response) {
    if (response->body.kind == HTTP_BODY_FILE && response->body.file != NULL) {
        fclose(response->body.file);
        response->body.file = NULL;
    }

    response->body.kind = HTTP_BODY_NONE;
}
