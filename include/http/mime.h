#ifndef HTTP_MIME_H
#define HTTP_MIME_H

typedef enum {
    MIME_TEXT_HTML,
    MIME_TEXT_CSS,
    MIME_TEXT_PLAIN,
    MIME_APPLICATION_JSON,
    MIME_IMAGE_PNG
} MimeType;

// Picks the type from the extension of `path`: the text after its last dot,
// compared case-sensitively. Unknown or missing extensions give MIME_TEXT_PLAIN.
MimeType mime_type_from_path(const char *path);

// Returns the value of the Content-Type header, such as "text/css; charset=UTF-8".
const char *mime_type_string(MimeType type);

#endif
