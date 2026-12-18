#ifndef HTTP_RESPONSE_H
#define HTTP_RESPONSE_H

#include <stddef.h>
#include <stdio.h>

#include "http/mime.h"
#include "http/status.h"

// Custom headers that one response can hold
#define HTTP_RESPONSE_MAX_HEADERS 20

typedef struct {
    const char *name;
    const char *value;
} HttpHeader;

// Where the body of a response comes from
typedef enum {
    HTTP_BODY_NONE, // no body
    HTTP_BODY_TEXT, // a string in memory
    HTTP_BODY_FILE  // an open file, read in chunks while it is sent
} HttpBodyKind;

typedef struct {
    HttpBodyKind kind;
    const char *text; // HTTP_BODY_TEXT: not copied, must stay valid until sent
    FILE *file;       // HTTP_BODY_FILE: owned by the response, closed by http_response_release()
} HttpBody;

// A response before it is sent. Handlers fill it; they never touch the socket.
// Strings are stored as pointers, not copied: they must stay valid until the
// response is sent.
typedef struct {
    HttpStatus status;
    MimeType content_type;
    size_t content_length;

    HttpHeader headers[HTTP_RESPONSE_MAX_HEADERS]; // custom headers, in the order they were added
    size_t header_count;

    HttpBody body;
} HttpResponse;

// Starts an empty response: no custom headers, no body, Content-Length 0.
void http_response_init(HttpResponse *response, HttpStatus status, MimeType content_type);

// Adds a custom header. Ignored once HTTP_RESPONSE_MAX_HEADERS headers were added.
void http_response_add_header(HttpResponse *response, const char *name, const char *value);

// Makes `text` the body. Content-Length is computed with strlen().
void http_response_set_text(HttpResponse *response, const char *text);

// Makes the open `file` the body, `size` bytes long. The response now owns the
// file: http_response_release() closes it.
void http_response_set_file(HttpResponse *response, FILE *file, size_t size);

// Writes the head (status line, headers and the empty line) into `buffer`.
// `server_name` is the value of the Server header, such as "AWetServerV1.0".
// Returns the number of bytes written, or 0 if the head doesn't fit.
size_t http_response_write_head(const HttpResponse *response, const char *server_name,
                                char *buffer, size_t size);

// Frees what the response owns: closes the file of an HTTP_BODY_FILE body.
// Call it once the response was sent, or won't be sent.
void http_response_release(HttpResponse *response);

#endif
