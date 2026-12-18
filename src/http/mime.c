#include "http/mime.h"

#include <string.h>

// Known file extensions. To support a new one, add a row here (and a MimeType
// value with its string if the type is new).
static const struct {
    const char *extension;
    MimeType type;
} EXTENSIONS[] = {
    { ".html", MIME_TEXT_HTML        },
    { ".htm",  MIME_TEXT_HTML        },
    { ".css",  MIME_TEXT_CSS         },
    { ".json", MIME_APPLICATION_JSON },
    { ".png",  MIME_IMAGE_PNG        },
};

static const size_t EXTENSION_COUNT = sizeof(EXTENSIONS) / sizeof(EXTENSIONS[0]);

MimeType mime_type_from_path(const char *path) {
    const char *extension = strrchr(path, '.');
    if (extension == NULL) {
        return MIME_TEXT_PLAIN;
    }

    for (size_t i = 0; i < EXTENSION_COUNT; i++) {
        if (strcmp(extension, EXTENSIONS[i].extension) == 0) {
            return EXTENSIONS[i].type;
        }
    }

    return MIME_TEXT_PLAIN;
}

const char *mime_type_string(MimeType type) {
    // No default case: the compiler warns (-Wswitch) when a type is added to
    // the enum but not here
    switch (type) {
        case MIME_TEXT_HTML:        return "text/html; charset=UTF-8";
        case MIME_TEXT_CSS:         return "text/css; charset=UTF-8";
        case MIME_TEXT_PLAIN:       return "text/plain; charset=UTF-8";
        case MIME_APPLICATION_JSON: return "application/json";
        case MIME_IMAGE_PNG:        return "image/png";
    }

    return "application/octet-stream";
}
