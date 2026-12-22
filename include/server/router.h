#pragma once

#include "http/request.h"
#include "http/response.h"

// Returns the answer of the first route in router.c that matches the method
// and the path. If none matches: 501 for an unknown method, 405 with an Allow
// header if the path has routes for other methods, or 404.
HttpResponse router_handle(const HttpRequest *request);
