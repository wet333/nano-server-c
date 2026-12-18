#ifndef HTTP_RESPONSE_H
#define HTTP_RESPONSE_H

#include <stddef.h>

#include "config.h"
#include "http/mime.h"
#include "http/status.h"

typedef struct {
    const char *name;
    const char *value;
} HttpHeader;

// A response before it is sent. Strings are stored as pointers, not copied:
// they must stay valid until the response is sent.
typedef struct {
    HttpStatus status;
    MimeType content_type;
    size_t content_length;

    HttpHeader headers[RESPONSE_MAX_HEADERS]; // custom headers, in the order they were added
    size_t header_count;

    const char *body; // in-memory body, or NULL when the caller sends the body itself
} HttpResponse;

// Starts an empty response: no custom headers, no body, Content-Length 0.
void http_response_init(HttpResponse *response, HttpStatus status, MimeType content_type);

// Adds a custom header. Ignored once RESPONSE_MAX_HEADERS headers were added.
void http_response_add_header(HttpResponse *response, const char *name, const char *value);

// Sets a text body. Content-Length is computed with strlen().
void http_response_set_body(HttpResponse *response, const char *body);

// Sets Content-Length for a body that the caller sends itself, such as a file.
void http_response_set_content_length(HttpResponse *response, size_t length);

// Writes the head (status line, headers and the empty line) into `buffer`.
// Returns the number of bytes written, or 0 if the head doesn't fit.
size_t http_response_write_head(const HttpResponse *response, char *buffer, size_t size);

// Sends the head, then the in-memory body if there is one.
// Returns 0, or -1 if sending failed.
int http_response_send(int socket_fd, const HttpResponse *response);

#endif
