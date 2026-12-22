#include "server/router.h"

#include <string.h>

#include "config.h"
#include "handlers/static_files.h"

#define ANY_PATH NULL

static HttpResponse serve_document_root(const HttpRequest *request) {
    return static_files_handle(DOCUMENT_ROOT, request->path);
}

// The first row that matches wins, so specific paths go before ANY_PATH
static const struct Route {
    HttpMethod method;
    const char *path; // without its leading '/', such as "health", or ANY_PATH
    HttpResponse (*handler)(const HttpRequest *request);
} ROUTES[] = {
    { HTTP_METHOD_GET,  ANY_PATH, serve_document_root },
    { HTTP_METHOD_HEAD, ANY_PATH, serve_document_root }, // connection.c drops the body
};

static const struct Route *find_route(HttpMethod method, const char *path) {
    for (size_t i = 0; i < sizeof(ROUTES) / sizeof(ROUTES[0]); i++) {
        const struct Route *route = &ROUTES[i];
        if (route->method == method && (route->path == ANY_PATH || strcmp(route->path, path) == 0)) {
            return route;
        }
    }
    return NULL;
}

HttpResponse router_handle(const HttpRequest *request) {
    const struct Route *route = find_route(request->method, request->path);
    if (route != NULL) {
        return route->handler(request);
    }
    if (request->method == HTTP_METHOD_UNKNOWN) { // such as "BREW", or a malformed line
        return http_response_text(HTTP_STATUS_NOT_IMPLEMENTED, "application/json",
                                  "{\"Error 501\": \"Method Not Implemented.\"}");
    }

    // The methods that have a route for this path, such as "GET, HEAD"
    char allow[64] = ""; // room for every name in http/method.c
    for (HttpMethod method = 0; method < HTTP_METHOD_UNKNOWN; method++) {
        if (find_route(method, request->path) != NULL) {
            size_t used = strlen(allow);
            snprintf(allow + used, sizeof(allow) - used, "%s%s", used > 0 ? ", " : "", http_method_name(method));
        }
    }
    if (allow[0] == '\0') {
        return http_response_text(HTTP_STATUS_NOT_FOUND, "application/json", "{\"Error 404\": \"Not found.\"}");
    }

    HttpResponse response = http_response_text(HTTP_STATUS_METHOD_NOT_ALLOWED, "application/json",
                                               "{\"Error 405\": \"Method Not Allowed.\"}");
    http_response_add_header(&response, "Allow", allow); // HTTP requires it with a 405
    return response;
}
