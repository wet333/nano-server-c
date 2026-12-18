#include "handlers/static_files.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "http/mime.h"
#include "util/log.h"

// Demo header sent with every 200 response. It has no meaning: it shows that
// custom headers work.
#define DEMO_HEADER_NAME  "Server-Token"
#define DEMO_HEADER_VALUE "987654321"

static const char NOT_FOUND_BODY[] = "{\"Error 404\": \"File Not found.\"}";

static void not_found(HttpResponse *response) {
    http_response_init(response, HTTP_STATUS_NOT_FOUND, MIME_APPLICATION_JSON);
    http_response_set_text(response, NOT_FOUND_BODY);
}

// Opens `path` inside the folder `root` and stores its size in `size`.
// Returns NULL, after logging why, unless it is a regular file that can be
// read. The log shows `path` as the client sent it, not the path on disk.
// The reasons are client errors, so they use log_info(), not log_error().
static FILE *open_regular_file(const char *root, const char *path, size_t *size) {
    // "pages/status.html" inside "." becomes "./pages/status.html"
    char file_path[PATH_MAX];
    int length = snprintf(file_path, sizeof(file_path), "%s/%s", root, path);
    if (length < 0 || (size_t)length >= sizeof(file_path)) {
        log_info("Can't open /%s: %s", path, strerror(ENAMETOOLONG));
        return NULL;
    }

    FILE *file = fopen(file_path, "rb");
    if (file == NULL) {
        log_info("Can't open /%s: %s", path, strerror(errno)); // usually "No such file or directory"
        return NULL;
    }

    struct stat info;
    if (fstat(fileno(file), &info) != 0) {
        log_error("Can't read the size of /%s: %s", path, strerror(errno));
        fclose(file);
        return NULL;
    }

    // fopen() also opens directories, such as "pages", or `root` itself for
    // "GET /". Their size means nothing and reading them fails.
    if (!S_ISREG(info.st_mode)) {
        log_info("Can't open /%s: %s", path, S_ISDIR(info.st_mode) ? strerror(EISDIR) : "Not a regular file");
        fclose(file);
        return NULL;
    }

    *size = (size_t)info.st_size;
    return file;
}

void static_files_handle(const char *root, const HttpRequest *request, HttpResponse *response) {
    const char *path = request->path;

    // Only files inside `root`: no absolute paths ("GET //etc/passwd") and no
    // ".." ("GET /../src/main.c"). Strict on purpose: it also rejects harmless
    // names such as "a..b".
    if (path[0] == '/' || strstr(path, "..") != NULL) {
        log_info("Blocked /%s: outside the document root", path);
        not_found(response);
        return;
    }

    size_t size;
    FILE *file = open_regular_file(root, path, &size);
    if (file == NULL) {
        not_found(response);
        return;
    }

    // The file stays open: it is read in chunks while the response is sent
    http_response_init(response, HTTP_STATUS_OK, mime_type_from_path(path));
    http_response_set_file(response, file, size);
    http_response_add_header(response, DEMO_HEADER_NAME, DEMO_HEADER_VALUE);
}
