#include "http/method.h"

#include <string.h>

// One table for both directions: name -> method and method -> name
static const struct {
    HttpMethod method;
    const char *name;
} METHOD_NAMES[] = {
    { HTTP_METHOD_GET,     "GET"     },
    { HTTP_METHOD_POST,    "POST"    },
    { HTTP_METHOD_PUT,     "PUT"     },
    { HTTP_METHOD_DELETE,  "DELETE"  },
    { HTTP_METHOD_PATCH,   "PATCH"   },
    { HTTP_METHOD_HEAD,    "HEAD"    },
    { HTTP_METHOD_OPTIONS, "OPTIONS" },
};

static const size_t METHOD_COUNT = sizeof(METHOD_NAMES) / sizeof(METHOD_NAMES[0]);

HttpMethod http_method_parse(const char *name, size_t length) {
    for (size_t i = 0; i < METHOD_COUNT; i++) {
        const char *known_name = METHOD_NAMES[i].name;

        // Same length and same characters: "GETX" must not match "GET"
        if (strlen(known_name) == length && strncmp(known_name, name, length) == 0) {
            return METHOD_NAMES[i].method;
        }
    }

    return HTTP_METHOD_UNKNOWN;
}

const char *http_method_name(HttpMethod method) {
    for (size_t i = 0; i < METHOD_COUNT; i++) {
        if (METHOD_NAMES[i].method == method) {
            return METHOD_NAMES[i].name;
        }
    }

    return "UNKNOWN";
}
