#include "handlers/connection.h"

#include <stdio.h>

#include "config.h"
#include "handlers/static_files.h"
#include "http/method.h"
#include "http/request.h"
#include "net/socket_io.h"

static void log_request(const HttpRequest *request) {
    printf("Request Method: %s\n", http_method_name(request->method));
    printf("Request Path: %s\n", request->path);
}

void connection_handle(int client_fd) {
    // 1. Receive: a single recv(), so only the first BUFFER_SIZE - 1 bytes count
    char buffer[BUFFER_SIZE];
    ssize_t received = socket_receive_text(client_fd, buffer, sizeof(buffer));

    if (received < 0) {
        perror("Error reading request");
        return;
    }
    if (received == 0) {
        printf("Client closed connection\n");
        return;
    }

    // 2. Parse and log
    HttpRequest request;
    http_request_parse(buffer, &request);
    log_request(&request);

    // 3. Respond: every request is answered as a file download, whatever its
    //    method. An empty path (malformed line, or "GET /") gives 404.
    static_files_serve(client_fd, request.path);
}
