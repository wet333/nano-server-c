#include "server/connection.h"

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "http/method.h"
#include "http/request.h"
#include "http/response.h"
#include "net/socket_io.h"
#include "server/router.h"
#include "util/log.h"

// A path that fits in the request must fit in HttpRequest.path, or the parser
// leaves it empty and the request is answered as if it were "GET /". Raise
// HTTP_PATH_MAX (http/request.h) along with REQUEST_MAX_BYTES.
_Static_assert(HTTP_PATH_MAX >= REQUEST_MAX_BYTES,
               "HTTP_PATH_MAX must be at least REQUEST_MAX_BYTES");

// Sends the file in FILE_CHUNK_SIZE chunks, so memory use doesn't depend on
// the file size. Returns 0 when the whole file was sent, or -1 as soon as a
// send fails.
static int send_file_body(int client_fd, FILE *file) {
    char chunk[FILE_CHUNK_SIZE];
    size_t chunk_length;

    while ((chunk_length = fread(chunk, 1, sizeof(chunk), file)) > 0) {
        if (socket_send_all(client_fd, chunk, chunk_length) != 0) {
            return -1;
        }
    }

    return 0;
}

// The only place that writes a response to the socket: the head, then the
// body, whatever its kind, unless `include_body` is false (for HEAD). Returns
// 0 when everything was sent, or -1 as soon as a send fails, usually because
// the client closed the connection.
static int send_response(int client_fd, const HttpResponse *response, bool include_body) {
    char head[RESPONSE_HEAD_MAX];
    size_t head_length = http_response_write_head(response, SERVER_NAME, head, sizeof(head));

    if (head_length == 0) {
        log_error("Response head doesn't fit in %zu bytes", sizeof(head));
        return -1;
    }

    if (socket_send_all(client_fd, head, head_length) != 0) {
        log_error("Can't send the response: %s", strerror(errno));
        return -1;
    }

    // HEAD: the same head as GET, Content-Length included, but no body
    if (!include_body) {
        return 0;
    }

    int result = 0;

    // No default case: the compiler warns (-Wswitch) when a body kind is
    // added to the enum but not here
    switch (response->body.kind) {
        case HTTP_BODY_NONE:
            break;
        case HTTP_BODY_TEXT:
            result = socket_send_all(client_fd, response->body.text, response->content_length);
            break;
        case HTTP_BODY_FILE:
            result = send_file_body(client_fd, response->body.file);
            break;
    }

    if (result != 0) {
        log_error("Can't send the response: %s", strerror(errno));
    }

    return result;
}

void connection_handle(int client_fd) {
    // 1. Limit the wait: without a timeout, a client that connects and sends
    //    nothing, or never reads the answer, blocks the server forever
    if (socket_set_timeout(client_fd, CLIENT_TIMEOUT_SECONDS) != 0) {
        log_error("Can't set the client timeout: %s", strerror(errno));
        return;
    }

    // 2. Receive: a single recv() of up to REQUEST_MAX_BYTES bytes. The + 1
    //    is room for the '\0' that socket_receive_text() adds.
    char buffer[REQUEST_MAX_BYTES + 1];
    ssize_t received = socket_receive_text(client_fd, buffer, sizeof(buffer));

    if (received < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            // Browsers open spare connections and often send nothing on them
            log_info("No request after %d seconds, closing the connection", CLIENT_TIMEOUT_SECONDS);
        } else {
            log_error("Can't read the request: %s", strerror(errno));
        }
        return;
    }
    if (received == 0) {
        log_info("Client closed the connection without sending a request");
        return;
    }

    // 3. Parse
    HttpRequest request;
    http_request_parse(buffer, &request);

    // 4. Route: the router picks the handler for this method and path, and
    //    the handler fills `response`. Neither touches the socket.
    HttpResponse response;
    router_handle(&request, &response);

    // 5. Send, then free what the response holds (the open file, if any)
    bool include_body = (request.method != HTTP_METHOD_HEAD);
    int result = send_response(client_fd, &response, include_body);
    http_response_release(&response);

    // 6. One log line per request: what was asked and what was answered
    log_info("%s /%s -> %d %s%s", http_method_name(request.method), request.path,
             (int)response.status, http_status_reason(response.status),
             (result == 0) ? "" : " (not fully sent)");
}
