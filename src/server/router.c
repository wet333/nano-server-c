#include "server/router.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "handlers/handler.h"
#include "handlers/static_files.h"
#include "http/method.h"

// A route path that matches every path
#define ANY_PATH NULL

typedef struct {
    HttpMethod method;
    const char *path; // exact path without its leading '/', such as "health", or ANY_PATH
    HttpHandler handler;
} Route;

// The HttpHandler for files: static_files_handle() with the folder from
// config.h. The handler module gets the folder as a parameter, so it doesn't
// depend on config.h; this file, part of the program layer, may.
static void serve_document_root(const HttpRequest *request, HttpResponse *response) {
    static_files_handle(DOCUMENT_ROOT, request, response);
}

// Every request the server answers, one row per method and path. The first
// row that matches wins, so rows with a specific path go before ANY_PATH rows.
static const Route ROUTES[] = {
    { HTTP_METHOD_GET,  ANY_PATH, serve_document_root },
    { HTTP_METHOD_HEAD, ANY_PATH, serve_document_root }, // connection.c drops the body
};

static const size_t ROUTE_COUNT = sizeof(ROUTES) / sizeof(ROUTES[0]);

static const char NOT_FOUND_BODY[]       = "{\"Error 404\": \"Not found.\"}";
static const char NOT_ALLOWED_BODY[]     = "{\"Error 405\": \"Method Not Allowed.\"}";
static const char NOT_IMPLEMENTED_BODY[] = "{\"Error 501\": \"Method Not Implemented.\"}";

// Returns the first route for this method and path, or NULL
static const Route *find_route(HttpMethod method, const char *path) {
    for (size_t i = 0; i < ROUTE_COUNT; i++) {
        const Route *route = &ROUTES[i];
        bool path_matches = (route->path == ANY_PATH) || strcmp(route->path, path) == 0;

        if (route->method == method && path_matches) {
            return route;
        }
    }

    return NULL;
}

// Returns the value of the Allow header for `path`: every method that has a
// route for it, such as "GET, HEAD". Empty if no route accepts the path.
static const char *allowed_methods(const char *path) {
    // static, not on the stack: the response keeps a pointer to this text
    // until it is sent, after this function has returned. One buffer is
    // enough because the server serves one client at a time.
    static char allow[64];
    size_t length = 0;
    allow[0] = '\0';

    // Every known method: HTTP_METHOD_UNKNOWN is the last value of the enum
    for (int i = 0; i < HTTP_METHOD_UNKNOWN; i++) {
        HttpMethod method = (HttpMethod)i;
        if (find_route(method, path) == NULL) {
            continue;
        }

        size_t space_left = sizeof(allow) - length;
        int written = snprintf(allow + length, space_left, "%s%s",
                               (length > 0) ? ", " : "", http_method_name(method));
        if (written < 0 || (size_t)written >= space_left) {
            allow[length] = '\0'; // doesn't fit: keep the methods written so far
            break;
        }
        length += (size_t)written;
    }

    return allow;
}

static void error_response(HttpResponse *response, HttpStatus status, const char *body) {
    http_response_init(response, status, MIME_APPLICATION_JSON);
    http_response_set_text(response, body);
}

void router_handle(const HttpRequest *request, HttpResponse *response) {
    const Route *route = find_route(request->method, request->path);
    if (route != NULL) {
        route->handler(request, response);
        return;
    }

    // Not an HTTP method that the server knows, such as "BREW". A malformed
    // request line also ends here: the parser leaves its method UNKNOWN.
    if (request->method == HTTP_METHOD_UNKNOWN) {
        error_response(response, HTTP_STATUS_NOT_IMPLEMENTED, NOT_IMPLEMENTED_BODY);
        return;
    }

    const char *allow = allowed_methods(request->path);
    if (allow[0] == '\0') {
        error_response(response, HTTP_STATUS_NOT_FOUND, NOT_FOUND_BODY);
        return;
    }

    // A known method, such as POST, that no route accepts for this path.
    // HTTP requires the Allow header with a 405.
    error_response(response, HTTP_STATUS_METHOD_NOT_ALLOWED, NOT_ALLOWED_BODY);
    http_response_add_header(response, "Allow", allow);
}
