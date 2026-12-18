#ifndef HANDLERS_STATIC_FILES_H
#define HANDLERS_STATIC_FILES_H

#include "http/request.h"
#include "http/response.h"

// Fills `response` with the file at the request's path inside the folder
// `root`, such as "." or "/var/www": 200 with the open file as its body, or
// 404 if the path could leave `root` (absolute, or with ".."), or names
// something that isn't a regular file (missing, a directory, unreadable).
//
// Not an HttpHandler itself, because it needs `root`: server/router.c wraps
// it in one that passes DOCUMENT_ROOT from config.h.
void static_files_handle(const char *root, const HttpRequest *request, HttpResponse *response);

#endif
