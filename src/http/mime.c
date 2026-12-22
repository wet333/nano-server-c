#include "http/mime.h"

#include <string.h>

// To support a new file type, add a row here
static const struct {
    const char *extension;
    const char *type;
} TYPES[] = {
    { ".html", "text/html; charset=UTF-8" },
    { ".htm",  "text/html; charset=UTF-8" },
    { ".css",  "text/css; charset=UTF-8"  },
    { ".json", "application/json"         },
    { ".png",  "image/png"                },
};

const char *mime_type_from_path(const char *path) {
    const char *extension = strrchr(path, '.');
    for (size_t i = 0; extension != NULL && i < sizeof(TYPES) / sizeof(TYPES[0]); i++) {
        if (strcmp(extension, TYPES[i].extension) == 0) {
            return TYPES[i].type;
        }
    }
    return "text/plain; charset=UTF-8";
}
