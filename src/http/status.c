#include "http/status.h"

const char *http_status_reason(HttpStatus status) {
    // No default case: the compiler warns (-Wswitch) when a status is added
    // to the enum but not here
    switch (status) {
        case HTTP_STATUS_OK:                 return "OK";
        case HTTP_STATUS_CREATED:            return "Created";
        case HTTP_STATUS_BAD_REQUEST:        return "Bad Request";
        case HTTP_STATUS_UNAUTHORIZED:       return "Unauthorized";
        case HTTP_STATUS_FORBIDDEN:          return "Forbidden";
        case HTTP_STATUS_NOT_FOUND:          return "Not Found";
        case HTTP_STATUS_METHOD_NOT_ALLOWED: return "Method Not Allowed";
        case HTTP_STATUS_INTERNAL_ERROR:     return "Internal Server Error";
        case HTTP_STATUS_NOT_IMPLEMENTED:    return "Not Implemented";
    }

    return "Unknown";
}
