#ifndef HANDLERS_HANDLER_H
#define HANDLERS_HANDLER_H

#include "http/request.h"
#include "http/response.h"

// What every handler looks like. It gets the parsed request and fills
// `response`, starting with http_response_init(). It never touches the socket:
// server/connection.c sends the response, then calls http_response_release().
// server/router.c picks the handler for each request.
typedef void (*HttpHandler)(const HttpRequest *request, HttpResponse *response);

#endif
