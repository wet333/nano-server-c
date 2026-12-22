#pragma once

#include <stddef.h>
#include <stdio.h>

#include "http/status.h"

// Room for the custom headers of one response
#define HTTP_RESPONSE_HEADERS_MAX 4096

// A response before it is sent. The body is `text` or `file`; if both are
// NULL, there is no body. `text` isn't copied: it must stay valid until it is
// sent. Whoever sends the response closes `file`.
typedef struct {
    HttpStatus status;
    const char *content_type;
    size_t content_length;
    const char *text;
    FILE *file;
    char headers[HTTP_RESPONSE_HEADERS_MAX]; // custom headers: "Name: value\r\n" lines
} HttpResponse;

// Returns a response with `text` as its body.
HttpResponse http_response_text(HttpStatus status, const char *content_type, const char *text);

// Adds a custom header. Ignored if it doesn't fit.
void http_response_add_header(HttpResponse *response, const char *name, const char *value);

// Writes the status line, the headers and the empty line into `buffer`.
// Returns the number of bytes written, or 0 if they don't fit.
size_t http_response_write_head(const HttpResponse *response, const char *server_name,
                                char *buffer, size_t size);
