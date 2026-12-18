#ifndef SERVER_ROUTER_H
#define SERVER_ROUTER_H

#include "http/request.h"
#include "http/response.h"

// Fills `response` for `request`: calls the handler of the first route in the
// table of router.c that matches the method and the path. If none matches:
//   - 501 Not Implemented for a method the server doesn't know, such as "BREW"
//   - 405 Method Not Allowed, with an Allow header, if the path has routes but
//     not for this method
//   - 404 Not Found if no route accepts the path at all
void router_handle(const HttpRequest *request, HttpResponse *response);

#endif
