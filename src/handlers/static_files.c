#include "handlers/static_files.h"

#include <errno.h>
#include <limits.h>
#include <string.h>
#include <sys/stat.h>

#include "http/mime.h"
#include "util/log.h"

HttpResponse static_files_handle(const char *root, const char *path) {
    // One byte more than the system accepts: a path that doesn't fit is cut to
    // a length that fopen() always rejects, so it can't open another file
    char file_path[PATH_MAX + 1];
    snprintf(file_path, sizeof(file_path), "%s/%s", root, path);

    FILE *file = NULL;
    struct stat info;

    // The reasons for a 404 are the client's mistakes: log_info(), not log_error()
    if (path[0] == '/' || strstr(path, "..") != NULL) { // strict: also blocks "a..b"
        log_info("Blocked /%s: outside the document root", path);
    } else if ((file = fopen(file_path, "rb")) == NULL || fstat(fileno(file), &info) != 0) {
        log_info("Can't open /%s: %s", path, strerror(errno));
    } else if (!S_ISREG(info.st_mode)) { // fopen() also opens directories
        log_info("Can't open /%s: %s", path, S_ISDIR(info.st_mode) ? strerror(EISDIR) : "Not a regular file");
    } else {
        HttpResponse response = {
            .status = HTTP_STATUS_OK,
            .content_type = mime_type_from_path(path),
            .content_length = (size_t)info.st_size,
            .file = file,
        };
        http_response_add_header(&response, "Server-Token", "987654321"); // a demo of custom headers
        return response;
    }

    if (file != NULL) {
        fclose(file);
    }
    return http_response_text(HTTP_STATUS_NOT_FOUND, "application/json", "{\"Error 404\": \"File Not found.\"}");
}
