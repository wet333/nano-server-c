#pragma once

#include "http/response.h"

// Answers with the file at `path` inside the folder `root`: 200 with the open
// file as its body, or 404 if the path could leave `root` (absolute, or with
// "..") or isn't a regular file that can be read.
HttpResponse static_files_handle(const char *root, const char *path);
