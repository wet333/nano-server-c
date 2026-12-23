#include "server/connection.h"

#include <errno.h>
#include <string.h>
#include <sys/socket.h>

#include "config.h"
#include "net/tcp.h"
#include "server/router.h"
#include "util/log.h"

// Otherwise a long path would be left empty and answered as if it were "GET /"
_Static_assert(HTTP_PATH_MAX >= REQUEST_MAX_BYTES,
               "HTTP_PATH_MAX must be at least REQUEST_MAX_BYTES");

// Sends the file in chunks, so memory use doesn't depend on its size
static bool send_file(int client_fd, FILE *file) {
    char chunk[FILE_CHUNK_SIZE];
    size_t length;
    while ((length = fread(chunk, 1, sizeof(chunk), file)) > 0) {
        if (!tcp_send_all(client_fd, chunk, length)) {
            return false;
        }
    }
    return true;
}

// Sends the head, then the body if `include_body`. Returns false, after
// logging why, if something wasn't sent.
static bool send_response(int client_fd, const HttpResponse *response, bool include_body) {
    char head[RESPONSE_HEAD_MAX];
    size_t head_length = http_response_write_head(response, SERVER_NAME, head, sizeof(head));
    if (head_length == 0) {
        log_error("Response head doesn't fit in %zu bytes", sizeof(head));
        return false;
    }

    bool sent = tcp_send_all(client_fd, head, head_length);
    if (sent && include_body && response->text != NULL) {
        sent = tcp_send_all(client_fd, response->text, response->content_length);
    } else if (sent && include_body && response->file != NULL) {
        sent = send_file(client_fd, response->file);
    }
    if (!sent) {
        log_error("Can't send the response: %s", strerror(errno));
    }
    return sent;
}

void connection_handle(int client_fd) {
    // Without a timeout, a silent client would block the server forever
    if (!tcp_set_timeout(client_fd, CLIENT_TIMEOUT_SECONDS)) {
        log_error("Can't set the client timeout: %s", strerror(errno));
        return;
    }

    char raw[REQUEST_MAX_BYTES + 1] = ""; // zeros: what is received always ends in '\0'
    ssize_t received = recv(client_fd, raw, REQUEST_MAX_BYTES, 0);
    if (received == 0) {
        log_info("Client closed the connection without sending a request");
        return;
    }
    if (received < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
        // Not an error: browsers open spare connections and often never use them
        log_info("No request after %d seconds, closing the connection", CLIENT_TIMEOUT_SECONDS);
        return;
    }
    if (received < 0) {
        log_error("Can't read the request: %s", strerror(errno));
        return;
    }

    HttpRequest request = http_request_parse(raw);
    HttpResponse response = router_handle(&request);
    bool sent = send_response(client_fd, &response, request.method != HTTP_METHOD_HEAD);
    if (response.file != NULL) {
        fclose(response.file);
    }

    log_info("%s /%s%s%s -> %d %s%s", http_method_name(request.method), request.path,
             request.query[0] != '\0' ? "?" : "", request.query,
             (int)response.status, http_status_reason(response.status), sent ? "" : " (not fully sent)");
}
