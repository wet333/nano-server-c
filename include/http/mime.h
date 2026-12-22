#pragma once

// Returns the Content-Type for the extension of `path`: the text after its
// last dot, compared case-sensitively. Unknown or missing extensions give
// "text/plain; charset=UTF-8".
const char *mime_type_from_path(const char *path);
