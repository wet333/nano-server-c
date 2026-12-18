#include "handlers/static_files.h"

#include <stdio.h>
#include <string.h>

#include "config.h"
#include "http/mime.h"
#include "http/response.h"
#include "net/socket_io.h"

// Demo header sent with every 200 response. It has no meaning: it shows that
// custom headers work.
#define DEMO_HEADER_NAME  "Server-Token"
#define DEMO_HEADER_VALUE "987654321"

static const char NOT_FOUND_BODY[] = "{\"Error 404\": \"File Not found.\"}";

// Size of an open file in bytes. Leaves the read position at the start.
static long file_size(FILE *file) {
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    return size;
}

static void send_not_found(int client_fd) {
    HttpResponse response;
    http_response_init(&response, HTTP_STATUS_NOT_FOUND, MIME_APPLICATION_JSON);
    http_response_set_body(&response, NOT_FOUND_BODY);
    http_response_send(client_fd, &response);
}

// Sends the status line and headers. The body follows with send_file_body().
static int send_file_head(int client_fd, const char *path, FILE *file) {
    HttpResponse response;
    http_response_init(&response, HTTP_STATUS_OK, mime_type_from_path(path));
    http_response_set_content_length(&response, (size_t)file_size(file));
    http_response_add_header(&response, DEMO_HEADER_NAME, DEMO_HEADER_VALUE);
    return http_response_send(client_fd, &response);
}

// Sends the file in BUFFER_SIZE chunks, so memory use doesn't depend on the
// file size. Returns 0 when the whole file was sent, or -1 as soon as a send
// fails, usually because the client closed the connection.
static int send_file_body(int client_fd, FILE *file) {
    char chunk[BUFFER_SIZE];
    size_t chunk_length;

    while ((chunk_length = fread(chunk, 1, sizeof(chunk), file)) > 0) {
        if (socket_send_all(client_fd, chunk, chunk_length) != 0) {
            perror("Error sending file");
            return -1;
        }
    }

    return 0;
}

void static_files_serve(int client_fd, const char *path) {
    printf("Reading file: %s\n", path);

    // Only files inside the working directory: no absolute paths
    // ("GET //etc/passwd") and no ".." ("GET /../src/main.c"). Strict on
    // purpose: it also rejects harmless names such as "a..b".
    if (path[0] == '/' || strstr(path, "..") != NULL) {
        printf("Blocked path outside the working directory: %s\n", path);
        send_not_found(client_fd);
        return;
    }

    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        perror("Error opening file");
        send_not_found(client_fd);
        return;
    }

    int result = send_file_head(client_fd, path, file);
    if (result == 0) {
        result = send_file_body(client_fd, file);
    }

    fclose(file);

    if (result == 0) {
        printf("File %s sent.\n", path);
    } else {
        printf("File %s was not fully sent.\n", path);
    }
}
