# Nano Server C: Technical Documentation

This document explains how Nano Server C works on the inside: how the code is organized, how a request moves through it, what the data structures look like and how to extend the server. For a short overview, build instructions and the list of supported HTTP features, see the [README](README.md).

The diagrams use [Mermaid](https://mermaid.js.org/), which GitHub renders automatically. To see them in the VS Code preview, install the *Markdown Preview Mermaid Support* extension.

All console output, traces and byte counts in this document come from running the code in this repository. Code marked as a **suggested change** is not in the repository yet.

## Contents

1. [Architecture](#1-architecture)
2. [Request lifecycle](#2-request-lifecycle)
3. [Process and sockets: `main.c`, `signals.c` and `net/`](#3-process-and-sockets-mainc-signalsc-and-net)
4. [Request parsing: `http/request.c`](#4-request-parsing-httprequestc)
5. [Response building: `http/response.c`](#5-response-building-httpresponsec)
6. [Request handling: `server/` and `handlers/`](#6-request-handling-server-and-handlers)
7. [Configuration and memory](#7-configuration-and-memory)
8. [Error handling](#8-error-handling)
9. [Build system](#9-build-system)
10. [Inspecting and debugging the server](#10-inspecting-and-debugging-the-server)
11. [Extending the server](#11-extending-the-server)
12. [Known issues](#12-known-issues)

---

## 1. Architecture

### Design at a glance

| Aspect | Design |
| --- | --- |
| Concurrency | One process, one thread, blocking I/O. Clients are served one after another. This is called an *iterative* server. |
| Connections | One request per connection. The server closes the socket after every response. |
| Content | Static files only, read from `DOCUMENT_ROOT`. Its default, `.`, is the folder the server is started in. |
| Request handling | A route table picks a handler for each method and path. Today `GET` and `HEAD` of any path download a file; other methods get `405` or `501`. |
| Logging | One line per request, with the time and a level, written by `util/log.c` alone. `http/` and `net/` never print: they return errors. |
| Configuration | Constants in `config.h`, read only by the program layer, which passes them down as function parameters. |
| Tests | `make test`: one program per module, with a one-header harness and no test library. |
| Dependencies | The C standard library and POSIX sockets. Nothing else. |

### Layers

The code is split into four layers. Each one has a single job and only calls the layers below it, never the ones above:

| Layer | Folder | Job | Knows about |
| --- | --- | --- | --- |
| Program | `src/main.c`, `src/signals.c`, `src/server/` | Starts the server, runs the accept loop, stops on `Ctrl+C`. For each client, `server/connection.c` receives the request, `server/router.c` picks the handler, and `connection.c` sends the response. | Everything below |
| Handlers | `src/handlers/` | Decides what to answer. Each handler gets a request and fills a response: `static_files.c` answers with a file from disk or a 404. | HTTP only: never the socket |
| HTTP | `src/http/` | The protocol: methods, status codes, MIME types, parsing requests, describing and writing responses. | Nothing: it only reads and writes memory |
| Network | `src/net/` | TCP sockets: open, accept, receive, send. | Nothing: no HTTP at all |

Because the layers only depend downwards, you can read and change one without the others. For example, the whole `http/` layer only reads and writes memory, so its tests in `tests/` need no network, and `net/tcp_server.c` could serve any protocol.

**One way in, one way out.** `server/connection.c` is the only module that reads from or writes to the client socket. In between, `server/router.c` looks the method and the path up in its route table and calls the matching handler. A handler such as `static_files_handle()` never sees the socket: it gets an `HttpRequest` and fills an `HttpResponse`, which `connection.c` then sends. Every response goes through the same code, so how responses are sent, such as dropping the body for `HEAD`, is decided in one place.

**One voice.** Only [src/util/log.c](src/util/log.c) writes to the console. `util/` is not a layer: it sits below all of them and calls nothing but the C library, so any layer may use it. In practice only `main.c`, `server/` and `handlers/` do. `http/` and `net/` never print: when a call fails they return `-1` or an error value, `errno` says why, and the caller decides whether it is worth a log line and with which words. See [The log](#the-log).

**Settings flow down.** Only the program layer reads [include/config.h](include/config.h): `main.c`, `server/connection.c` and `server/router.c`. The layers below get each value as a function parameter: the port and the backlog in `tcp_server_open()`, the timeout in `socket_set_timeout()`, the server name in `http_response_write_head()` and the document root in `static_files_handle()`. So `handlers/`, `http/` and `net/` compile, and can be tested, without the server's settings. The two limits that size structs of `http/` live in its own headers. See [`config.h`](#configh).

### Modules

```mermaid
graph TD
    subgraph program["Program"]
        main["main.c<br/>accept loop"]
        signals["signals.c<br/>Ctrl+C, SIGTERM, SIGPIPE"]
        connection["server/connection.c<br/>one client: receive, send"]
        router["server/router.c<br/>method + path → handler"]
    end
    subgraph handlers["handlers/"]
        files["static_files.c<br/>a file or 404"]
    end
    subgraph http["http/"]
        request["request.c<br/>parse the request line"]
        method["method.c<br/>GET ⇄ HTTP_METHOD_GET"]
        response["response.c<br/>describe and write the head"]
        status["status.c<br/>404 → Not Found"]
        mime["mime.c<br/>.css → text/css"]
    end
    subgraph net["net/"]
        tcp["tcp_server.c<br/>open, accept, close"]
        io["socket_io.c<br/>receive, send all"]
    end
    subgraph util["util/"]
        log["log.c<br/>time, level, message"]
    end

    main --> signals
    main --> tcp
    main --> connection
    connection --> io
    connection --> request
    connection --> router
    connection --> response
    connection --> method
    connection --> status
    router --> files
    router --> response
    router --> method
    request --> method
    files --> response
    files --> mime
    response --> status
    response --> mime
    main --> log
    connection --> log
    files --> log
```

Every arrow is a function call, and every arrow points down or stays inside a layer. `util/` is drawn last because it depends on nothing in the project.

| Source | Header | Responsibility | Does I/O |
| --- | --- | --- | --- |
| [src/main.c](src/main.c) | none | Entry point. Sets up signals, opens the socket, runs the accept loop and shuts down. | Yes |
| [src/signals.c](src/signals.c) | [include/signals.h](include/signals.h) | Turns `SIGINT` and `SIGTERM` into a stop request and ignores `SIGPIPE`. | No |
| [src/net/tcp_server.c](src/net/tcp_server.c) | [include/net/tcp_server.h](include/net/tcp_server.h) | Creates the listening socket, accepts clients and closes the socket. | Yes |
| [src/net/socket_io.c](src/net/socket_io.c) | [include/net/socket_io.h](include/net/socket_io.h) | Receives text from a socket, and sends a whole buffer even when `send()` sends less. | Yes |
| [src/http/method.c](src/http/method.c) | [include/http/method.h](include/http/method.h) | Converts between method names and the `HttpMethod` enum. | No |
| [src/http/status.c](src/http/status.c) | [include/http/status.h](include/http/status.h) | Gives the reason phrase of each status code. | No |
| [src/http/mime.c](src/http/mime.c) | [include/http/mime.h](include/http/mime.h) | Picks a MIME type from a file extension and gives its `Content-Type` string. | No |
| [src/http/request.c](src/http/request.c) | [include/http/request.h](include/http/request.h) | Parses the request line into an `HttpRequest`. | No |
| [src/http/response.c](src/http/response.c) | [include/http/response.h](include/http/response.h) | The `HttpResponse` model, writing its head into a buffer, and closing the file of a file body. | No |
| [src/server/connection.c](src/server/connection.c) | [include/server/connection.h](include/server/connection.h) | Serves one client: receive, parse, ask the router for a response, send it, log one line. The only module that uses the client socket. | Yes |
| [src/server/router.c](src/server/router.c) | [include/server/router.h](include/server/router.h) | The route table: calls the handler for the method and the path, or fills a `405`, `501` or `404`. | No |
| none | [include/handlers/handler.h](include/handlers/handler.h) | `HttpHandler`, the signature that every handler has. | No |
| [src/handlers/static_files.c](src/handlers/static_files.c) | [include/handlers/static_files.h](include/handlers/static_files.h) | A handler: fills a response with a file from disk, or with 404. | Opens files, never the socket |
| [src/util/log.c](src/util/log.c) | [include/util/log.h](include/util/log.h) | The only code that writes to the console: `log_info()` to stdout, `log_error()` to stderr, one line each with the time and the level. | Yes: stdout and stderr |
| none | [include/config.h](include/config.h) | The server's settings: port, backlog, timeout, document root, server name and buffer sizes. Only `main.c` and `server/` include it. | No |

### Naming conventions

- **Files and folders** match the layers: `include/http/request.h` declares what `src/http/request.c` defines.
- **Public functions** start with the name of their module: `tcp_server_open()`, `http_request_parse()`, `static_files_handle()`. When you see a call, you know which file to open.
- **Private helpers** are `static` and have no prefix: `parse_path()`, `send_file_body()`. They can't be called from other files.
- **Types** use `PascalCase` (`HttpRequest`), and **enum values** use the type as a prefix (`HTTP_METHOD_GET`, `HTTP_STATUS_NOT_FOUND`, `MIME_TEXT_HTML`).

---

## 2. Request lifecycle

### Sequence

This is what happens when a browser asks for `/styles.css`:

```mermaid
sequenceDiagram
    autonumber
    participant C as Client
    participant M as main.c
    participant N as server/connection.c
    participant R as http/request.c
    participant T as server/router.c
    participant F as static_files.c
    participant H as http/response.c
    participant D as Disk

    M->>D: check_document_root(): realpath(".") is a folder
    M->>M: tcp_server_open(8080)
    C->>M: TCP connect, returned by tcp_server_accept()
    M->>N: connection_handle(fd)
    N->>N: socket_set_timeout(fd, 5 s)
    C->>N: GET /styles.css HTTP/1.1, read by socket_receive_text()
    N->>R: http_request_parse(buffer, &request)
    R-->>N: method = GET, path = "styles.css"
    N->>T: router_handle(&request, &response)
    T->>T: find_route(GET, "styles.css"): the GET row
    T->>F: serve_document_root(): static_files_handle(".", &request, &response)
    F->>D: fopen("./styles.css"), the only open of the file
    F->>D: fstat(): a regular file of 40,104 bytes
    F->>H: http_response_init(), set_file(), add_header()
    F-->>N: response: 200, body = the open file
    N->>H: http_response_write_head()
    N->>C: send_response(): socket_send_all() the head
    loop until the whole file is sent
        N->>D: fread() up to 4 KB
        N->>C: socket_send_all() the chunk
    end
    N->>H: http_response_release(): fclose()
    N-->>M: return
    M->>C: close(fd)
```

### Main loop

[src/main.c](src/main.c) is short enough to read in one go. It only connects the modules, so the whole life of the server is visible in one place:

```c
static int check_document_root(void) {
    char absolute_path[PATH_MAX];
    struct stat info;

    if (realpath(DOCUMENT_ROOT, absolute_path) == NULL || stat(absolute_path, &info) != 0) {
        log_error("Can't serve files from %s: %s", DOCUMENT_ROOT, strerror(errno));
        return -1;
    }
    if (!S_ISDIR(info.st_mode)) {
        log_error("Can't serve files from %s: %s", DOCUMENT_ROOT, strerror(ENOTDIR));
        return -1;
    }

    log_info("Serving files from %s", absolute_path);
    return 0;
}

int main(void) {
    signals_setup();

    if (check_document_root() != 0) {
        return EXIT_FAILURE;
    }

    TcpServer server;
    if (tcp_server_open(&server, SERVER_PORT, LISTEN_BACKLOG) != 0) {
        log_error("Can't listen on port %d: %s", SERVER_PORT, strerror(errno));
        return EXIT_FAILURE;
    }
    log_info("Listening on http://localhost:%d", SERVER_PORT);

    // One client at a time: accept, answer, close, repeat
    while (!signals_stop_requested()) {
        int client_fd = tcp_server_accept(&server);
        if (client_fd < 0) {
            // EINTR: Ctrl+C interrupted the wait. Not an error: the loop
            // checks the stop flag again.
            if (errno != EINTR) {
                log_error("Can't accept a connection: %s", strerror(errno));
            }
            continue;
        }

        connection_handle(client_fd);
        close(client_fd);
    }

    log_info("Shutting down");
    tcp_server_close(&server);
    log_info("Server stopped");

    return EXIT_SUCCESS;
}
```

The same loop as a flowchart:

```mermaid
flowchart TD
    A(["start"]) --> S["signals_setup()<br/>SIGINT, SIGTERM, SIGPIPE"]
    S --> CR{"check_document_root()<br/>realpath, stat"}
    CR -- "-1" --> X1(["log the reason, exit 1"])
    CR -- "0" --> B{"tcp_server_open(8080)<br/>socket, setsockopt, bind, listen"}
    B -- "-1" --> X1
    B -- "0" --> R{"signals_stop_requested()?"}
    R -- "no" --> D{"tcp_server_accept()"}
    D -- "-1: Ctrl+C, or an error that is logged" --> R
    D -- "client fd" --> H["connection_handle(fd)<br/>receive, parse, respond, log"]
    H --> J["close(fd)"]
    J --> R
    R -- "yes" --> Z["tcp_server_close()"]
    Z --> X(["exit 0"])
```

`check_document_root()` runs before the port is opened. If `DOCUMENT_ROOT` isn't a folder, every request would get a 404, so the server refuses to start and says why, such as `Can't serve files from missing: No such file or directory`. When the root is fine, its absolute path is the first log line, so the console says which folder is served.

The socket has a clear owner: `main()` accepts the client, so `main()` closes it. `connection_handle()` only uses it. Errors follow the same idea: `tcp_server_open()` and `tcp_server_accept()` only return `-1`, and `main()` decides what to log. An `EINTR` from `Ctrl+C` isn't logged at all, because it isn't an error. See [Stopping the server](#stopping-the-server) for how `Ctrl+C` gets the loop to end.

### What the console shows

Each request gives one line, written after the response was sent, so it can say whether all of it went out:

```text
11:27:09 INFO  Serving files from /home/you/nano-server-c/bin        ← check_document_root(): the absolute path
11:27:09 INFO  Listening on http://localhost:8080                    ← tcp_server_open() succeeded
11:27:09 INFO  GET /styles.css -> 200 OK                             ← connection.c, after the last chunk
11:27:09 INFO  Can't open /missing.html: No such file or directory   ← static_files_handle(): why the 404
11:27:09 INFO  GET /missing.html -> 404 Not Found
11:27:09 INFO  POST /index.html -> 405 Method Not Allowed            ← the router answered
^C11:27:15 INFO  Shutting down                                       ← Ctrl+C interrupted accept()
11:27:15 INFO  Server stopped                                        ← tcp_server_close()
```

The terminal prints `^C` when you press `Ctrl+C`, without a line break, so it ends up in front of the next line. The path is shown with its `/`, as the client sent it. `INFO` lines go to stdout and `ERROR` lines to stderr, so `./server 2> errors.log` keeps only the errors. See [The log](#the-log).

### What the operating system sees

`strace` lists every system call the server makes. This is the trace for one `curl http://localhost:8080/styles.css` followed by `Ctrl+C`, filtered to the interesting calls. Memory addresses and paths will differ on your machine:

```bash
cd bin
strace -e trace=rt_sigaction,getcwd,newfstatat,fstat,socket,setsockopt,bind,listen,accept,recvfrom,sendto,openat,close ./server
```

```text
rt_sigaction(SIGINT, {sa_handler=0x60a9fdbf90e8, sa_mask=[], sa_flags=SA_RESTORER, sa_restorer=0x7c429dc45330}, NULL, 8) = 0
rt_sigaction(SIGTERM, {sa_handler=0x60a9fdbf90e8, sa_mask=[], sa_flags=SA_RESTORER, sa_restorer=0x7c429dc45330}, NULL, 8) = 0
rt_sigaction(SIGPIPE, {sa_handler=SIG_IGN, sa_mask=[PIPE], sa_flags=SA_RESTORER|SA_RESTART, sa_restorer=0x7c429dc45330}, {sa_handler=SIG_DFL, sa_mask=[], sa_flags=0}, 8) = 0
getcwd("/home/you/nano-server-c/bin", 1024) = 28
newfstatat(AT_FDCWD, "/home/you/nano-server-c/bin", {st_mode=S_IFDIR|0775, st_size=4096, ...}, 0) = 0
openat(AT_FDCWD, "/etc/localtime", O_RDONLY|O_CLOEXEC) = 3
close(3)                                = 0
socket(AF_INET, SOCK_STREAM, IPPROTO_IP) = 3
setsockopt(3, SOL_SOCKET, SO_REUSEADDR, [1], 4) = 0
bind(3, {sa_family=AF_INET, sin_port=htons(8080), sin_addr=inet_addr("0.0.0.0")}, 16) = 0
listen(3, 3)                            = 0
accept(3, NULL, NULL)                   = 4
setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\5\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0
setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\5\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0
recvfrom(4, "GET /styles.css HTTP/1.1\r\nHost: "..., 4096, 0, NULL, NULL) = 87
openat(AT_FDCWD, "./styles.css", O_RDONLY) = 5
fstat(5, {st_mode=S_IFREG|0664, st_size=40104, ...}) = 0
sendto(4, "HTTP/1.1 200 OK\r\nContent-Type: t"..., 149, 0, NULL, 0) = 149
fstat(5, {st_mode=S_IFREG|0664, st_size=40104, ...}) = 0
sendto(4, "/* ============================="..., 4096, 0, NULL, 0) = 4096
sendto(4, "tion: no-preference) {\n    html "..., 4096, 0, NULL, 0) = 4096
...                                       six more chunks of 4096 bytes
sendto(4, "in-left: 0.35rem;\n    padding: 0"..., 3240, 0, NULL, 0) = 3240
close(5)                                = 0
close(4)                                = 0
accept(3, NULL, NULL)                   = ? ERESTARTSYS (To be restarted if SA_RESTART is set)
--- SIGINT {si_signo=SIGINT, si_code=SI_USER, si_pid=3598248, si_uid=1000} ---
close(3)                                = 0
+++ exited with 0 +++
```

How to read it:

- The three `rt_sigaction` calls come from `signals_setup()`. `SIGINT` and `SIGTERM` get a handler **without** `SA_RESTART`, and `SIGPIPE` is ignored (`SIG_IGN`). See [Stopping the server](#stopping-the-server).
- `getcwd` and `newfstatat` come from `check_document_root()`: `realpath(".")` asks the kernel for the current folder, and `stat()` checks that it is a folder. Both happen before `socket()`, so a wrong `DOCUMENT_ROOT` stops the server before it takes the port.
- **fd 3** is the listening socket and **fd 4** is the connection with this client. See [Listening socket and connected socket](#listening-socket-and-connected-socket).
- `setsockopt(..., SO_REUSEADDR, ...)` lets the server bind the port again right after a restart.
- `openat("/etc/localtime")` comes from the first log line: `localtime_r()` reads the time zone once, and the C library keeps it. The file was fd 3 for a moment, so the socket gets fd 3 after it.
- `accept(3, NULL, NULL)`: the server doesn't ask for the client's address, because it doesn't use it.
- The two `setsockopt` calls on fd 4 come from `socket_set_timeout()`: a 16-byte `struct timeval` of 5 seconds, one for receiving and one for sending. On 64-bit Linux `SO_RCVTIMEO` and `SO_SNDTIMEO` are the options that strace names `_OLD`. The `_NEW` ones exist for 32-bit systems.
- `recv()` and `send()` show up as `recvfrom` and `sendto` because glibc implements them with those system calls.
- `recvfrom` asks for at most 4096 bytes: `REQUEST_MAX_BYTES`. The buffer has one byte more, for the `'\0'` terminator.
- The file is opened **once**, as `./styles.css`: `DOCUMENT_ROOT`, a `/` and the path. The first `fstat(5)` is `open_regular_file()` checking that fd 5 is a regular file and reading its size. The second one comes from the C library, before the first `fread()`: it asks for the file's block size, to size its own buffer.
- The headers go out in one 149-byte `sendto`. The body follows in `FILE_CHUNK_SIZE` chunks of 4 KB: 9 × 4,096 + 3,240 = 40,104 bytes, the size of `styles.css`.
- The log lines don't appear here, because the filter leaves out `write`. Each one is a single `write(1, ...)` or `write(2, ...)`.
- On `Ctrl+C`, the blocked `accept()` is interrupted. `ERESTARTSYS` is the kernel's internal code. Because the handler has no `SA_RESTART`, the call returns `-1` with `errno == EINTR` to the program, the loop ends, `close(3)` releases the listening socket and the process exits with 0.

---

## 3. Process and sockets: `main.c`, `signals.c` and `net/`

### `TcpServer`

```c
typedef struct {
    int socket_fd; // the listening socket, or -1 once closed
    int port;      // the port passed to tcp_server_open()
} TcpServer;
```

### `tcp_server.c`

| Function | Returns | Purpose |
| --- | --- | --- |
| `int tcp_server_open(TcpServer *server, int port, int backlog)` | `0`, or `-1` with `errno` set | Creates, configures, binds and starts the listening socket. |
| `int tcp_server_accept(const TcpServer *server)` | The client's socket, or `-1` with `errno` set | Waits for the next client. `errno` is `EINTR` when `Ctrl+C` interrupted the wait. |
| `void tcp_server_close(TcpServer *server)` | nothing | Closes the listening socket and sets `socket_fd` to `-1`. |

`tcp_server_open()` runs these steps:

| Step | Call | What it does |
| --- | --- | --- |
| 1 | `socket(AF_INET, SOCK_STREAM, 0)` | Creates an IPv4 TCP socket. Returns `-1` on failure. |
| 2 | `setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, ...)` | Allows binding the port while connections from a previous run are still in `TIME_WAIT`. See [Stopping the server](#stopping-the-server). |
| 3 | Fills a `sockaddr_in` | `INADDR_ANY` means all network interfaces (`0.0.0.0`). `htons(port)` converts the port to network byte order. |
| 4 | `bind()` | Attaches the socket to the port. Fails if another process is listening on it. |
| 5 | `listen(fd, LISTEN_BACKLOG)` | Marks the socket as passive. The kernel queues up to 3 connections while the server is busy with another client. |

If a step fails, the function closes the half-built socket and returns `-1`, with `errno` still saying why: it saves `errno` before `close()` and puts it back, because a successful call may change it too. It prints nothing and doesn't call `exit()`: what to say and whether to stop are the job of `main()`, which logs `Can't listen on port 8080: Address already in use` and returns `EXIT_FAILURE`.

### `socket_io.c`

| Function | Returns | Purpose |
| --- | --- | --- |
| `int socket_set_timeout(int fd, int seconds)` | `0`, or `-1` on error | Sets `SO_RCVTIMEO` and `SO_SNDTIMEO`, so `recv()` and `send()` fail with `EAGAIN` after `seconds` without progress, instead of waiting forever. |
| `ssize_t socket_receive_text(int fd, char *buffer, size_t size)` | Bytes received, `0` if the client closed the connection, `-1` on error | One `recv()` of up to `size - 1` bytes, then a `'\0'` terminator. |
| `int socket_send_all(int fd, const void *data, size_t length)` | `0`, or `-1` on error | Calls `send()` until every byte is sent. |

`send()` may send **fewer bytes** than it was asked to, for example when a signal interrupts it. `socket_send_all()` keeps a pointer to the next byte and sends the rest. If `send()` sent only 1,460 of 4,096 bytes, the loop would go on like this:

```text
  data: [■■■■■■■■■■■■■■■■■■■■■■■■■■■■■■■■■■■■■■■■]   length = 4096
         └─ send() returned 1460 ─┘
         next_byte += 1460, length -= 1460  → send() the remaining 2636 bytes
```

If `send()` fails with `EINTR` before it sent anything, it tries again, so a `Ctrl+C` during a download doesn't cut the file short. Any other error, usually `EPIPE` or `ECONNRESET` from a client that left, returns `-1`.

The client timeout also ends here. When the time runs out after part of the chunk was sent, `send()` returns that part and the loop sends the rest. When nothing could be sent in time, `send()` fails with `EAGAIN` and the function returns `-1`. So a client that stops reading is dropped after one or two timeouts, about 5 to 10 seconds.

### Listening socket and connected socket

A TCP server uses two kinds of sockets. The listening socket only accepts new connections. Each call to `accept()` returns a new connected socket that is used to talk to that one client:

```text
                         ┌───────────────────────────────────────┐
  client ── connect() ──▶│ fd 3: listening socket                │  created once by tcp_server_open()
                         │ bound to 0.0.0.0:8080                 │  closed by tcp_server_close()
                         └───────────────────┬───────────────────┘
                                             │ tcp_server_accept()
                                             ▼
                         ┌───────────────────────────────────────┐
  client ◀─── bytes ────▶│ fd 4: connected socket                │  one per client
                         │ recv() the request, send() a response │  closed by main() after the response
                         └───────────────────────────────────────┘
```

### Stopping the server

When you press `Ctrl+C`, the terminal sends `SIGINT` to the server. By default that signal kills the process on the spot: no code of the program runs, and the kernel closes its file descriptors. The server handles the signal so that it can stop in an orderly way:

```mermaid
sequenceDiagram
    participant U as You
    participant K as Kernel
    participant S as signals.c
    participant M as main.c

    M->>K: accept() blocks, waiting for a client
    U->>K: Ctrl+C
    K->>S: SIGINT runs on_stop_signal()
    S->>S: stop_requested = 1
    K-->>M: accept() returns -1, errno = EINTR
    M->>S: signals_stop_requested() is true, the loop ends
    M->>K: tcp_server_close()
    M->>M: log 'Server stopped', return 0
```

`signals_setup()` in [src/signals.c](src/signals.c) does three things:

1. **Installs `on_stop_signal()` for `SIGINT` and `SIGTERM`.** The handler only sets `stop_requested = 1`. A signal handler can interrupt the program at any instruction, so it should do as little as possible. Writing a `volatile sig_atomic_t` is the standard safe choice. The flag is `static`, so other files can only read it through `signals_stop_requested()`.
2. **Leaves out `SA_RESTART`.** With `SA_RESTART`, the kernel would restart the interrupted `accept()` automatically and the loop would never see the flag. Without it, `accept()` returns `-1` with `errno == EINTR`. That's why the code uses `sigaction()` here: on Linux, `signal()` sets `SA_RESTART`.
3. **Ignores `SIGPIPE`.** See [Clients that disconnect early](#clients-that-disconnect-early).

`SIGTERM`, which `kill <pid>` sends by default, takes the same path. If the signal arrives while a request is being served, the request finishes first, and then the loop checks the flag.

**Why the port could stay busy after stopping.** Even when the process dies from the signal, the kernel closes the listening socket. What stays behind are the **client connections**. TCP keeps every connection that a side closed first in the `TIME_WAIT` state for about 60 seconds, so that late packets from that connection can't be mistaken for a new one. Nano Server C always closes first (`Connection: close`), so after serving requests, the kernel holds several `TIME_WAIT` entries on port 8080:

```text
$ ss -tan | grep -E '127.0.0.1:8080 +127'
TIME-WAIT 0       0       127.0.0.1:8080       127.0.0.1:57068
TIME-WAIT 0       0       127.0.0.1:8080       127.0.0.1:57064
```

The local side is the server's port 8080, and the peer is the port the client used for that connection.

By default, `bind()` refuses a port that appears in any of those entries and fails with `Address already in use`. `SO_REUSEADDR` tells the kernel to allow the bind anyway. It still refuses if another process is actively **listening** on the port, so two servers can't run on the same port by accident.

So the two pieces solve different problems. `tcp_server_close()` on shutdown is good practice and makes the exit explicit. `SO_REUSEADDR` is what makes an immediate restart work.

### A small race

If `Ctrl+C` arrives just after the loop has checked `signals_stop_requested()` but before `accept()` starts blocking, `accept()` isn't interrupted, and the server stops only after the next request. A second `Ctrl+C` stops it right away. Closing this gap completely needs `pselect()` or a self-pipe, which is more than this server needs.

---

## 4. Request parsing: `http/request.c`

### Data structures

```c
// include/http/method.h
typedef enum {
    HTTP_METHOD_GET,
    HTTP_METHOD_POST,
    HTTP_METHOD_PUT,
    HTTP_METHOD_DELETE,
    HTTP_METHOD_PATCH,
    HTTP_METHOD_HEAD,
    HTTP_METHOD_OPTIONS,
    HTTP_METHOD_UNKNOWN
} HttpMethod;

// include/http/request.h
typedef struct {
    HttpMethod method;
    char path[HTTP_PATH_MAX]; // without its leading '/'; empty for "GET /", malformed lines and paths that don't fit
} HttpRequest;
```

The path is copied into the struct itself, so an `HttpRequest` owns all its data: there is no `malloc()` and nothing to free. `HTTP_PATH_MAX` (4096) is defined in `http/request.h`, next to the struct, so `http/` doesn't need `config.h`. A request is never longer than `REQUEST_MAX_BYTES`, and a check at compile time keeps `HTTP_PATH_MAX` at least that large, so the path always fits. See [`config.h`](#configh).

### Parsing functions

| Function | Returns | Purpose |
| --- | --- | --- |
| `void http_request_parse(const char *raw, HttpRequest *request)` | nothing | Fills `request` from the first line of `raw`. Only reads memory: no sockets, no files. |
| `HttpMethod http_method_parse(const char *name, size_t length)` | The method, or `HTTP_METHOD_UNKNOWN` | Looks the name up in the `METHOD_NAMES` table in [src/http/method.c](src/http/method.c). |
| `const char *http_method_name(HttpMethod method)` | `"GET"`, `"POST"`... or `"UNKNOWN"` | The same table, the other way round. Used for the log. |

Reading the socket isn't part of parsing: `connection_handle()` receives the bytes with `socket_receive_text()` and then hands them to `http_request_parse()`. That split is what lets the parser run without a network.

### Step by step

Take this request, as curl sends it:

```text
GET /pages/status.html HTTP/1.1\r\n
Host: localhost:8080\r\n
Accept: */*\r\n
\r\n
```

1. **Find the request line.** `strcspn(raw, "\r\n")` gives the length of the first line: everything before the first `\r` or `\n`. The headers after it are ignored. Nothing is copied: the parser works with a pointer and a length inside the receive buffer.
2. **Split off the method.** `memchr()` finds the first space in the line. If there is none, the line is malformed and the parser stops with `HTTP_METHOD_UNKNOWN` and an empty path.
3. **Parse the method.** `http_method_parse()` compares the text before the space with every name in the table. Both the length and the characters must match, so `GETX` doesn't match `GET`, and lowercase `get` is `UNKNOWN`.
4. **Parse the path.** `parse_path()` gets the rest of the line, skips one leading `/` if there is one, and stops at the next space, the one before the HTTP version:

   ```text
     G E T   / p a g e s / s t a t u s . h t m l   H T T P / 1 . 1
           ▲ ▲ ▲                                 ▲
           │ │ └─ text after skipping '/'        └─ path_end = memchr(text, ' ', length)
           │ └─ rest = space + 1
           └─ space = memchr(line, ' ', line_length)

     path = "pages/status.html"   (path_end - text = 17 bytes)
   ```

5. **Store the path.** The 17 bytes are copied into `request->path` and a `'\0'` is added.

### Parsing results

These results come from calling `http_request_parse()` directly. [tests/test_request.c](tests/test_request.c) checks every row:

| Request line | `method` | `path` | Notes |
| --- | --- | --- | --- |
| `GET /index.html HTTP/1.1` | `GET` | `"index.html"` | |
| `GET /pages/status.html HTTP/1.1` | `GET` | `"pages/status.html"` | |
| `POST /index.html HTTP/1.1` | `POST` | `"index.html"` | No route for `POST`: the router answers 405. |
| `DELETE /index.html HTTP/1.1` | `DELETE` | `"index.html"` | No route for `DELETE`: the router answers 405. |
| `get /index.html HTTP/1.1` | `UNKNOWN` | `"index.html"` | Methods are case-sensitive. An unknown method gets 501. |
| `GET / HTTP/1.1` | `GET` | `""` | An empty path. The file path is then the document root itself, a directory, so the response is 404. |
| `GET /index.html?v=1 HTTP/1.1` | `GET` | `"index.html?v=1"` | The query string becomes part of the file name. |
| `GET //etc/passwd HTTP/1.1` | `GET` | `"/etc/passwd"` | An absolute path. `static_files_handle()` blocks it before `fopen()` and answers 404. |
| `GET index.html HTTP/1.1` | `GET` | `"index.html"` | No leading `/`: nothing is skipped. |
| `GET /notes.txt` | `GET` | `"notes.txt"` | No HTTP version: the path ends with the line. |
| `GET ` | `GET` | `""` | Nothing after the space. |
| `HELLO` | `UNKNOWN` | `""` | No space, so the line is malformed. The method is `UNKNOWN`, so the router answers 501. |

The parser never reads outside the request line, whatever the input. It works with lengths instead of looking for `'\0'`, and it checks that a `/` is really there before skipping it.

---

## 5. Response building: `http/response.c`

### Status codes

[src/http/status.c](src/http/status.c) has one `case` per status. The `switch` has no `default`, so if you add a value to the enum and forget its phrase, `-Wall` warns you.

| Enum value | Code | `http_status_reason()` | Sent by the server |
| --- | --- | --- | --- |
| `HTTP_STATUS_OK` | 200 | `"OK"` | ✅ A file |
| `HTTP_STATUS_CREATED` | 201 | `"Created"` | |
| `HTTP_STATUS_BAD_REQUEST` | 400 | `"Bad Request"` | |
| `HTTP_STATUS_UNAUTHORIZED` | 401 | `"Unauthorized"` | |
| `HTTP_STATUS_FORBIDDEN` | 403 | `"Forbidden"` | |
| `HTTP_STATUS_NOT_FOUND` | 404 | `"Not Found"` | ✅ No such file, or a blocked path |
| `HTTP_STATUS_METHOD_NOT_ALLOWED` | 405 | `"Method Not Allowed"` | ✅ A known method without a route, such as `POST` |
| `HTTP_STATUS_INTERNAL_ERROR` | 500 | `"Internal Server Error"` | |
| `HTTP_STATUS_NOT_IMPLEMENTED` | 501 | `"Not Implemented"` | ✅ An unknown method, such as `BREW` |

### MIME types

[src/http/mime.c](src/http/mime.c) holds everything about content types: the table of known extensions and the string of each type.

| Enum value | `mime_type_string()` | Extensions |
| --- | --- | --- |
| `MIME_TEXT_HTML` | `text/html; charset=UTF-8` | `.html`, `.htm` |
| `MIME_TEXT_CSS` | `text/css; charset=UTF-8` | `.css` |
| `MIME_TEXT_PLAIN` | `text/plain; charset=UTF-8` | any other, or none |
| `MIME_APPLICATION_JSON` | `application/json` | `.json` |
| `MIME_IMAGE_PNG` | `image/png` | `.png` |

### `HttpResponse`

```c
typedef struct {
    const char *name;
    const char *value;
} HttpHeader;

typedef enum {
    HTTP_BODY_NONE, // no body
    HTTP_BODY_TEXT, // a string in memory
    HTTP_BODY_FILE  // an open file, read in chunks while it is sent
} HttpBodyKind;

typedef struct {
    HttpBodyKind kind;
    const char *text;                         // HTTP_BODY_TEXT
    FILE *file;                               // HTTP_BODY_FILE, closed by http_response_release()
} HttpBody;

typedef struct {
    HttpStatus status;
    MimeType content_type;
    size_t content_length;                    // value of the Content-Length header

    HttpHeader headers[HTTP_RESPONSE_MAX_HEADERS]; // custom headers, in the order they were added
    size_t header_count;

    HttpBody body;
} HttpResponse;
```

An `HttpResponse` **describes** a response: it holds everything needed to send it, but sending is not its job. A handler fills one, and `connection.c` sends it.

`http_response_add_header()` and `http_response_set_text()` store **pointers** and don't copy the strings. The strings must stay valid until the response has been sent. String literals always meet this requirement.

A file body is different: the response **owns** the open `FILE *`. Whoever sends the response calls `http_response_release()` afterwards, which closes it, even if sending failed.

### Response functions

| Function | Purpose |
| --- | --- |
| `http_response_init(res, status, type)` | Sets the status and the content type, and clears the headers, the body and the length. |
| `http_response_add_header(res, name, value)` | Adds a custom header. After `HTTP_RESPONSE_MAX_HEADERS` (20) headers, new ones are ignored. |
| `http_response_set_text(res, text)` | Makes a string the body. The length is computed with `strlen()`. |
| `http_response_set_file(res, file, size)` | Makes an open file the body, `size` bytes long. The response now owns the file. |
| `http_response_write_head(res, server_name, buffer, size)` | Writes the status line, the headers and the empty line into `buffer`, with `server_name` as the value of the `Server` header. Returns the number of bytes, or `0` if they don't fit. Only touches memory. |
| `http_response_release(res)` | Closes the file of a file body. Call it once the response was sent, or won't be sent. |

None of these functions does I/O on the socket. Sending is done by `send_response()` in [src/server/connection.c](src/server/connection.c), the only place that writes a response to a client.

### Example: building a response

A handler only fills the response:

```c
void hello_handle(const HttpRequest *request, HttpResponse *response) {
    (void)request;
    http_response_init(response, HTTP_STATUS_OK, MIME_TEXT_PLAIN);
    http_response_add_header(response, "Cache-Control", "no-store");
    http_response_set_text(response, "Hello from Nano Server C\n");
}
```

`connection.c` then sends it. The bytes that go out (every line ends in `\r\n`):

```text
HTTP/1.1 200 OK
Content-Type: text/plain; charset=UTF-8
Content-Length: 25
Connection: close
Server: AWetServerV1.0
Cache-Control: no-store

Hello from Nano Server C
```

[tests/test_response.c](tests/test_response.c) checks this head byte for byte.

### Two ways to send a body

```text
 HTTP_BODY_TEXT (the 404 response)              HTTP_BODY_FILE (files)
 ─────────────────────────────────              ──────────────────────
 http_response_set_text(res, json)              http_response_set_file(res, file, size)

 send_response() sends the head,                send_response() sends the head,
   then the string                                then send_file_body() sends the file
                                                  in 4 KB chunks

 The body is a string in memory                 The body can be of any size
 Text only (the length comes from strlen)       Works for binary files
```

In both cases the head goes out first, in one `send()`, and both go through the same `send_response()`. For the 404 response that is a 121-byte head followed by the 32-byte JSON body.

### Writing the head

`http_response_write_head()` builds the head with a small `TextBuffer`: a buffer, its size, how much is used so far, and an `overflow` flag. Each `text_append()` call writes one line with `vsnprintf()` right after the previous one:

```c
TextBuffer head = { .data = buffer, .size = size, .length = 0, .overflow = false };

text_append(&head, "HTTP/1.1 %d %s\r\n", ...);       // status line
text_append(&head, "Content-Type: %s\r\n", ...);     // headers that every response has
text_append(&head, "Content-Length: %zu\r\n", ...);
text_append(&head, "Connection: close\r\n");
text_append(&head, "Server: %s\r\n", server_name);   // a parameter: http/ doesn't read config.h
for (...) text_append(&head, "%s: %s\r\n", ...);      // custom headers
text_append(&head, "\r\n");                           // an empty line ends the head

return head.overflow ? 0 : head.length;
```

The byte layout of the head for a 777-byte HTML file:

```text
offset  bytes written                                 length after the call
──────  ────────────────────────────────────────────  ─────────────────────
     0  HTTP/1.1 200 OK\r\n                           17
    17  Content-Type: text/html; charset=UTF-8\r\n    57
    57  Content-Length: 777\r\n                       78
    78  Connection: close\r\n                         97
    97  Server: AWetServerV1.0\r\n                    121
   121  Server-Token: 987654321\r\n                   146
   146  \r\n                                          148
```

**Why the `overflow` flag matters.** `vsnprintf()` returns the length the text **needed**, which can be more than it wrote. If the code simply added that number, a head longer than the buffer would move `length` past the end, and `size - length` would wrap around to a huge `size_t`, so the next write would run past the buffer. `text_append()` compares the result with the space left. When the text doesn't fit, it sets `overflow`, and every later call does nothing. The caller gets `0` and `send_response()` reports `Response head doesn't fit in 4096 bytes` instead of sending a broken head.

---

## 6. Request handling: `server/` and `handlers/`

Three modules share the work, and each has one question to answer:

| Module | Question |
| --- | --- |
| `server/connection.c` | How do bytes get in and out? |
| `server/router.c` | Which handler answers this method and path? |
| `handlers/static_files.c` | What is the answer? |

### `connection_handle()`

[src/server/connection.c](src/server/connection.c) serves one client in six steps:

```mermaid
flowchart TD
    A["connection_handle(fd)"] --> T{"socket_set_timeout()<br/>CLIENT_TIMEOUT_SECONDS"}
    T -- "-1" --> X["log_error: Can't set the client timeout"]
    T -- "0" --> B{"socket_receive_text()"}
    B -- "-1, EAGAIN" --> W["log_info: No request after 5 seconds"]
    B -- "-1, other" --> E["log_error: Can't read the request"]
    B -- "0" --> F["log_info: Client closed the connection"]
    B -- "n bytes" --> P["http_request_parse()"]
    P --> S["router_handle(&request, &response)<br/>fills the response, sends nothing"]
    S --> R["send_response(fd, &response, include_body)<br/>head, then the body unless HEAD"]
    R --> K["http_response_release()<br/>closes the file, if any"]
    K --> G["log_info: GET /index.html -> 200 OK<br/>one line per request"]
    X --> Z
    W --> Z
    E --> Z(["return: main() closes the socket"])
    F --> Z
    G --> Z
```

It is the only module that uses the client socket. It doesn't decide what to answer: that is the router's job.

**The log line comes last.** It says what was asked and what was answered, and adds `(not fully sent)` when a send failed, so it can only be written after sending. A timeout with no request is logged with `log_info()`, not `log_error()`: browsers open spare connections and often never use them.

**`HEAD` is handled here, for every route.** The router sends `HEAD` to the same handler as `GET`, so the head is the same, `Content-Length` included. `send_response()` then returns right after the head when `include_body` is false.

| Function | Purpose |
| --- | --- |
| `void connection_handle(int client_fd)` | Public. Serves one client, from receiving its request to sending the response. |
| `static int send_response(int client_fd, const HttpResponse *response, bool include_body)` | Writes the head with `http_response_write_head()` and sends it, then sends the body according to its kind, unless `include_body` is false. Returns `0`, or `-1` as soon as a send fails. |
| `static int send_file_body(int client_fd, FILE *file)` | Sends the file in `FILE_CHUNK_SIZE` chunks. Returns `0` when the whole file was sent, or `-1` as soon as a send fails. |

### `router_handle()`

[src/server/router.c](src/server/router.c) holds the route table: one row per method and path that the server answers.

```c
static void serve_document_root(const HttpRequest *request, HttpResponse *response) {
    static_files_handle(DOCUMENT_ROOT, request, response);
}

static const Route ROUTES[] = {
    { HTTP_METHOD_GET,  ANY_PATH, serve_document_root },
    { HTTP_METHOD_HEAD, ANY_PATH, serve_document_root }, // connection.c drops the body
};
```

A row's path is an exact path without its leading `/`, such as `"health"`, or `ANY_PATH`. The first row that matches both the method and the path wins, so rows with a specific path go before the `ANY_PATH` rows. Every handler in the table has the same type, `HttpHandler`, declared in [include/handlers/handler.h](include/handlers/handler.h):

```c
typedef void (*HttpHandler)(const HttpRequest *request, HttpResponse *response);
```

`static_files_handle()` also needs the folder to serve, so it doesn't have this type. `serve_document_root()` adapts it: it is an `HttpHandler` that calls `static_files_handle()` with `DOCUMENT_ROOT`. The router belongs to the program layer, so it may read `config.h`, and the handler doesn't have to.

When no row matches, the router fills an error response itself:

```mermaid
flowchart TD
    A["router_handle(&request, &response)"] --> B{"find_route(method, path)"}
    B -- "a row" --> H["row.handler(&request, &response)"]
    B -- "NULL" --> U{"method UNKNOWN?<br/>BREW, get, a malformed line"}
    U -- "yes" --> N501["501 Not Implemented"]
    U -- "no" --> W{"allowed_methods(path)<br/>methods with a row for this path"}
    W -- "none" --> N404["404 Not Found"]
    W -- "GET, HEAD" --> N405["405 Method Not Allowed<br/>Allow: GET, HEAD"]
```

HTTP requires the `Allow` header in a 405 response. `allowed_methods()` builds it by asking `find_route()` about every known method, so a method that appears in several rows is listed once. The text lives in a `static` buffer, not on the stack, because the response keeps a pointer to it until `connection.c` has sent it. One buffer is enough while the server serves one client at a time.

| Function | Purpose |
| --- | --- |
| `void router_handle(const HttpRequest *request, HttpResponse *response)` | Public. Calls the handler of the first matching row, or fills a 501, 405 or 404. |
| `static void serve_document_root(const HttpRequest *request, HttpResponse *response)` | The `HttpHandler` of the file rows: calls `static_files_handle()` with `DOCUMENT_ROOT`. |
| `static const Route *find_route(HttpMethod method, const char *path)` | Returns the first row for this method and path, or `NULL`. |
| `static const char *allowed_methods(const char *path)` | Returns the value of the `Allow` header for `path`, such as `"GET, HEAD"`. Empty if no row accepts the path. |

### `static_files_handle()`

```mermaid
flowchart TD
    A["static_files_handle(root, &request, &response)"] --> P{"path absolute<br/>or with '..'?"}
    P -- "yes" --> C["not_found()<br/>404 with a JSON body"]
    P -- "no" --> B{"open_regular_file()<br/>root + '/' + path, fopen(), fstat()"}
    B -- "NULL: missing, a directory,<br/>a path too long" --> C
    B -- "FILE * and its size" --> H["200, MIME type, size, Server-Token<br/>http_response_set_file(): the response owns the file"]
    C --> Z(["return: connection.c sends the response"])
    H --> Z
```

A handler never touches the socket: it gets the request and fills the response. It may log, though: a 404 alone doesn't say why, so it logs `Blocked /../src/main.c: outside the document root`, `Can't open /missing.html: No such file or directory` or `Can't open /pages: Is a directory`. They use `log_info()`, because these are the client's mistakes, not the server's.

**The folder is a parameter.** `static_files_handle()` gets the folder to serve as its first argument and never reads `config.h`. Its test, [tests/test_static_files.c](tests/test_static_files.c), serves `tests/fixtures/site` this way, without changing the working directory of the process.

The file is opened **once**, here, and the same `FILE *` travels in the response until `connection.c` has sent it and `http_response_release()` closes it. The file can't disappear between checking that it exists and reading it. `fstat()` also asks about the open file, not about its name, so the type and the size that are checked belong to the file that is read.

| Function | Purpose |
| --- | --- |
| `void static_files_handle(const char *root, const HttpRequest *request, HttpResponse *response)` | Public. Fills `response` with the file at the request's path inside `root`, or with a 404. |
| `static FILE *open_regular_file(const char *root, const char *path, size_t *size)` | Joins `root` and `path`, opens the file and checks with `fstat()` that it is a regular file. Returns it with its size, or `NULL` after logging why. |
| `static void not_found(HttpResponse *response)` | Fills the 404 response. |

### From URL path to file

`open_regular_file()` joins `DOCUMENT_ROOT`, a `/` and the path, and opens the result. The default root, `.`, is the folder the server is started in, so with it the result depends on where you start the server:

| Server started in | `DOCUMENT_ROOT` | Request | File opened | Result |
| --- | --- | --- | --- | --- |
| `bin/` | `"."` | `GET /index.html` | `./index.html` | 200 |
| `bin/` | `"."` | `GET /samples/info.json` | `./samples/info.json` | 200 |
| `bin/` | `"."` | `GET /samples` | `./samples` | 404: a directory |
| `bin/` | `"."` | `GET /` | `./` | 404: the root itself is a directory |
| project root | `"."` | `GET /index.html` | `./index.html` | 404: there is no such file |
| project root | `"."` | `GET /bin/index.html` | `./bin/index.html` | 200. The page loads, but its demo buttons ask for `/samples/...`, which isn't there: start the server in `bin/` for the demo. |
| project root | `"bin"` | `GET /index.html` | `bin/index.html` | 200 |

An absolute root, such as `"/var/www"`, doesn't depend on where the server is started. Either way, the first log line shows the absolute path of the folder that is served.

### MIME detection

`mime_type_from_path()` uses `strrchr(path, '.')` to find the **last** dot in the whole path, then looks the rest of the string up in the `EXTENSIONS` table. The comparison is case-sensitive. [tests/test_mime.c](tests/test_mime.c) checks every row:

| File name | Text after the last dot | `Content-Type` |
| --- | --- | --- |
| `index.html` | `.html` | `text/html; charset=UTF-8` |
| `pages/status.html` | `.html` | `text/html; charset=UTF-8` |
| `data.json` | `.json` | `application/json` |
| `archive.tar.gz` | `.gz` | `text/plain; charset=UTF-8` |
| `PHOTO.PNG` | `.PNG` | `text/plain; charset=UTF-8` (uppercase doesn't match) |
| `README` | none | `text/plain; charset=UTF-8` |
| `v1.2/notes` | `.2/notes` | `text/plain; charset=UTF-8` (the dot belongs to a directory name) |

### Streaming

```text
  file on disk                chunk[4096]                    client socket
 ┌──────────────┐   fread()   ┌──────────────┐  send_all()  ┌──────────────┐
 │  the file    │ ──────────▶ │ ≤ 4096 bytes │ ───────────▶ │    fd 4      │
 └──────────────┘             └──────────────┘              └──────────────┘
        repeat until fread() returns 0, or stop when a send fails
```

Memory use stays at `FILE_CHUNK_SIZE`, 4 KB, whatever the file size. For example, `bin/image_0001.png` is 2,056,264 bytes, so it is sent as 502 full chunks plus a final chunk of 72 bytes: 503 `send()` calls.

### Clients that disconnect early

A browser can close the connection before the file is fully sent: the user reloads the page, closes the tab, or a script cancels a download. The server only finds out on its next `send()` to that socket:

```mermaid
sequenceDiagram
    participant C as Client
    participant K as Kernel
    participant S as Server

    S->>C: send() chunk 1, 2, 3 ...
    C->>K: closes the connection mid-download
    K-->>S: the socket is now broken
    S->>K: send() next chunk
    Note over K,S: Without SIG_IGN, the kernel would raise SIGPIPE and kill the process (exit code 141)
    K-->>S: SIGPIPE is ignored, so send() returns -1 with errno EPIPE or ECONNRESET
    S->>S: stop streaming, log the error, return to main(), close(fd), accept the next client
```

Two pieces make this safe:

1. `signals_setup()` in [src/signals.c](src/signals.c) calls `signal(SIGPIPE, SIG_IGN)`. A write to a broken connection fails with an error code instead of killing the process.
2. `send_file_body()` in [src/server/connection.c](src/server/connection.c) checks the result of every `socket_send_all()`. On the first failure it stops reading the file, instead of trying to send the rest of a 2 MB file to a dead socket, and returns `-1`. The file is still closed: `connection_handle()` calls `http_response_release()` whether sending worked or not.

The console then shows:

```text
11:27:31 ERROR Can't send the response: Connection reset by peer
11:27:31 INFO  GET /image_0001.png -> 200 OK (not fully sent)
```

### Notes on the file handling code

- **Directories get 404.** On Linux, `fopen()` succeeds on a directory, so `open_regular_file()` checks the type with `fstat()` and `S_ISREG()`. Without that check, `ftell()` would report `LONG_MAX` for the size and `fread()` would fail: `GET /pages` would get `200 OK` with `Content-Length: 9223372036854775807` and an empty body. `GET /` needs the check too: its path is empty, so the file path is the root folder itself.
- **Every 200 response includes `Server-Token: 987654321`.** It is a demo header with no real purpose, defined as `DEMO_HEADER_NAME` and `DEMO_HEADER_VALUE` at the top of [src/handlers/static_files.c](src/handlers/static_files.c).

---

## 7. Configuration and memory

### `config.h`

The server's settings live in [include/config.h](include/config.h). Only the program layer includes it, and it passes each value down as a function parameter, so `handlers/`, `http/` and `net/` don't depend on it:

| Constant | Value | Read by | Used for |
| --- | --- | --- | --- |
| `SERVER_PORT` | `8080` | `main.c` | The port passed to `tcp_server_open()`. |
| `LISTEN_BACKLOG` | `3` | `main.c` | The connection queue passed to `listen()`. |
| `CLIENT_TIMEOUT_SECONDS` | `5` | `connection.c` | How long `recv()` and `send()` wait on a client without progress before they give up. See [`socket_io.c`](#socket_ioc). |
| `DOCUMENT_ROOT` | `"."` | `main.c`, `router.c` | The folder files are served from. `main()` checks it at startup, and `serve_document_root()` passes it to `static_files_handle()`. A relative path is relative to the folder the server is started in. |
| `SERVER_NAME` | `"AWetServerV1.0"` | `connection.c` | The value of the `Server` header, passed to `http_response_write_head()`. |
| `REQUEST_MAX_BYTES` | `4096` | `connection.c` | The longest request that is read. The buffer has one byte more, for the `'\0'`. |
| `RESPONSE_HEAD_MAX` | `4096` | `connection.c` | The buffer the head is written into. A head is about 150 bytes, so there is plenty of room. |
| `FILE_CHUNK_SIZE` | `4096` | `connection.c` | The piece of a file that is read and sent at a time. |

Each buffer has its own constant, so larger file chunks, for example, don't make the request buffer larger.

Two limits size structs of `http/`, so they live in its headers, next to those structs:

| Constant | Header | Value | Used for |
| --- | --- | --- | --- |
| `HTTP_PATH_MAX` | [include/http/request.h](include/http/request.h) | `4096` | The `path` array of `HttpRequest`, `'\0'` included. It equals `PATH_MAX` on Linux. |
| `HTTP_RESPONSE_MAX_HEADERS` | [include/http/response.h](include/http/response.h) | `20` | The custom header array of `HttpResponse`. |

**Two limits that must agree.** Any path that fits in a request must fit in `HttpRequest.path`. Otherwise the parser would leave it empty, and the request would be answered as if it were `GET /`. `connection.c` checks this when it compiles:

```c
_Static_assert(HTTP_PATH_MAX >= REQUEST_MAX_BYTES,
               "HTTP_PATH_MAX must be at least REQUEST_MAX_BYTES");
```

If you raise `REQUEST_MAX_BYTES` to 8192 and forget `HTTP_PATH_MAX`, `make` stops with `error: static assertion failed: "HTTP_PATH_MAX must be at least REQUEST_MAX_BYTES"`.

### Memory per request

| Buffer | Where | Size | Lives until |
| --- | --- | --- | --- |
| `buffer` | `connection_handle()`, stack | 4,097 B: `REQUEST_MAX_BYTES + 1` | `connection_handle()` returns |
| `request` (`HttpRequest`) | `connection_handle()`, stack | 4,100 B: `HTTP_PATH_MAX` and the method | `connection_handle()` returns |
| `response` (`HttpResponse`) | `connection_handle()`, stack | 368 B | `connection_handle()` returns |
| `file_path` | `open_regular_file()`, stack | 4,096 B: `PATH_MAX` | The file is open |
| `head` | `send_response()`, stack | 4,096 B: `RESPONSE_HEAD_MAX` | The head is sent |
| `chunk` | `send_file_body()`, stack | 4,096 B: `FILE_CHUNK_SIZE` | The file is sent |
| `FILE` | `fopen()`, inside the C library | Small | `http_response_release()` calls `fclose()` |
| `allow` | `allowed_methods()`, `static` | 64 B | The whole run. Only used for 405 responses. |

The server's own code never calls `malloc()`: every buffer lives on the stack and disappears when its function returns, so there is nothing to free and nothing to leak. Valgrind confirms it, with `0 errors` and `0 bytes in use at exit` after a run that includes 404s, directories, malformed requests and an aborted download.

---

## 8. Error handling

### Who reports an error

The modules that can fail split the work in two:

- **`net/` and `http/` report.** A failed call returns `-1` (or `0` from `http_response_write_head()`), and `errno` says why when a system call failed. They never print, so they can be reused and tested without a console.
- **`main.c`, `server/` and `handlers/` decide.** They know what the failure means for the server, so they choose the words and the level, and call the log.

For example, when port 8080 is busy, `bind()` fails with `EADDRINUSE`, `tcp_server_open()` returns `-1`, and `main()` logs `Can't listen on port 8080: Address already in use`.

### The log

[include/util/log.h](include/util/log.h) has two functions. Both take a `printf` format without the final `\n`:

| Function | Writes to | Level | Used for |
| --- | --- | --- | --- |
| `void log_info(const char *format, ...)` | stdout | `INFO` | Normal events: the server started, one line per request, why a 404 happened. |
| `void log_error(const char *format, ...)` | stderr | `ERROR` | Failures on the server's side: a port that can't be opened, a send that failed. |

Each call writes one line: the time, the level padded to five characters, and the message. For the text of `errno`, the caller passes `strerror(errno)` as an argument.

**Each line is written at once.** When stdout is a terminal, the C library sends a line as soon as it ends. When it is a file or a pipe, as with `./server > server.log` or `./server | tee server.log`, the library keeps the text in a 4 KB buffer, so the log would show up late, and out of order with stderr, which has no buffer. `log.c` calls `fflush()` after each line, so the order is always right.

`format(printf, 1, 2)` in the header lets the compiler check the arguments against the format, as it does for `printf()`.

### What happens when

| Situation | What the code does | What happens |
| --- | --- | --- |
| `DOCUMENT_ROOT` doesn't exist or isn't a folder | `realpath()` or `stat()` fails, or the result isn't a directory | `main()` logs `Can't serve files from missing: No such file or directory` (or `Not a directory`) and returns 1, before it opens the port. |
| Another process is listening on the port | `bind()` fails, and `tcp_server_open()` returns `-1` with `errno` set to `EADDRINUSE` | `main()` logs `Can't listen on port 8080: Address already in use` and returns 1. Connections left in `TIME_WAIT` by a previous run don't cause this. |
| `accept()` fails | `tcp_server_accept()` returns `-1` | `main()` logs `Can't accept a connection` and the reason, and the loop goes on. |
| `Ctrl+C` or `SIGTERM` | The handler sets the stop flag and `accept()` returns `-1` with `EINTR`, which `main()` doesn't log | The loop ends, the listening socket is closed and the process exits with 0. |
| A client connects and closes without sending anything | `recv()` returns 0 | The log shows `Client closed the connection without sending a request`. |
| `recv()` fails | `socket_receive_text()` returns -1 | The log shows `ERROR Can't read the request` and the reason. |
| A client connects and sends nothing | After `CLIENT_TIMEOUT_SECONDS`, `recv()` fails with `EAGAIN` | The log shows `No request after 5 seconds, closing the connection` and the server serves the next client. |
| A client stops reading during a download | After one or two timeouts, `send()` fails with `EAGAIN` | The log shows `Can't send the response: Resource temporarily unavailable` and `GET /image_0001.png -> 200 OK (not fully sent)`. |
| The request line has no space | The parser leaves the method `UNKNOWN` and the path empty, and no route matches | 501 Not Implemented. It should be 400: see [Known issues](#12-known-issues). |
| An unknown method, such as `BREW` | No route matches and the method is `UNKNOWN` | 501 Not Implemented with a JSON body. |
| A known method without a route, such as `POST` | No route matches, but other methods have routes for the path | 405 Method Not Allowed, with `Allow: GET, HEAD` and a JSON body. |
| The file doesn't exist or can't be read | `fopen()` fails | 404 with a JSON body, and the log says why: `Can't open /missing.html: No such file or directory`. A missing permission is also answered with 404, not 403. |
| The path is a directory, or `GET /` | `fopen()` succeeds, but `fstat()` says it isn't a regular file | 404, and the log shows `Can't open /pages: Is a directory`. For `GET /` the path is empty, so the file path is the root folder itself. |
| The path is too long for the file system | The joined path doesn't fit in `PATH_MAX`, or `fopen()` fails with `ENAMETOOLONG` | 404, and the log shows `Can't open /…: File name too long`. |
| The response head doesn't fit in `RESPONSE_HEAD_MAX` | `http_response_write_head()` returns 0 | Nothing is sent. The log shows `Response head doesn't fit in 4096 bytes`, then the request line with `(not fully sent)`. |
| The client disconnects during a download | `SIGPIPE` is ignored, so `send()` returns -1 and streaming stops | The log shows `Can't send the response: Broken pipe` (or `Connection reset by peer`) and the server serves the next client. |

---

## 9. Build system

```mermaid
flowchart LR
    S["src/**/*.c"] -- "gcc -Iinclude -Wall -Wextra -g -MMD -MP -c" --> O["build/**/*.o"]
    S -. "-MMD -MP" .-> D["build/**/*.d<br/>headers each file uses"]
    O -- "gcc (link)" --> E["bin/server"]
    I["include/**/*.h"] -.->|"listed in the .d files,<br/>so make tracks them"| S
    T["tests/test_*.c"] -- "gcc ... -c" --> TO["build/tests/*.o"]
    TO -- "gcc (link), with every<br/>object but main.o" --> TB["build/tests/test_*<br/>run by make test"]
    O -.-> TB
```

| Variable | Value | Meaning |
| --- | --- | --- |
| `CC` | `gcc` | Compiler. |
| `CFLAGS` | `-Iinclude -Wall -Wextra -g` | Header search path, warnings, debug symbols for gdb. |
| `DEPFLAGS` | `-MMD -MP` | gcc writes a `.d` file next to each object with the headers that source includes. |
| `SRCS` | Every `.c` under `src/`, subfolders included | Found with `find`, so new source files are compiled automatically. |
| `OBJS` | `build/<path>.o` for each source | `src/http/request.c` becomes `build/http/request.o`. |
| `DEPS` | `build/<path>.d` for each object | Included at the end of the Makefile with `-include`. |
| `TARGET` | `bin/server` | The final executable. |
| `TEST_SRCS` | Every `tests/test_*.c` | Found with `wildcard`, so a new test program is built automatically. |
| `TEST_BINS` | `build/tests/test_<name>` for each test | One program per test file. |
| `SERVER_OBJS` | `OBJS` without `build/main.o` | What each test program links with: the whole server but its `main()`, because the test has its own. |

| Command | Effect |
| --- | --- |
| `make` | Compiles the sources that changed, or that include a header that changed, and links `bin/server`. |
| `make test` | Builds the test programs in `build/tests/` and runs them from the project root. Prints one line per program that passes, everything a program that fails wrote, and exits with an error if one failed. See [With the tests](#with-the-tests). |
| `make clean` | Deletes `build/` and `bin/server`. The demo site in `bin/` stays. |

Header tracking in practice: after `touch include/http/mime.h`, `make` recompiles exactly the five files that include it, directly or through `http/response.h`: `http/mime.c`, `http/response.c`, `handlers/static_files.c`, `server/connection.c` and `server/router.c`. `make test` also recompiles the four tests that include it: `test_mime.c`, `test_response.c`, `test_router.c` and `test_static_files.c`.

### Things to watch out for

- **The `-include $(DEPS)` line must stay at the end of the Makefile.** If it came before `all`, the first rule of a `.d` file would become the default target.
- **The tests run from the project root.** `tests/fixtures/site` and `DOCUMENT_ROOT` (`.`) are relative paths. `make test` runs them there; to run one program by hand, run it from the root too: `./build/tests/test_router`.
- **`bin/server` is tracked by git**, so every rebuild shows up as a modified file in `git status`.
- **`compile_flags.txt`** contains `-Iinclude` so that clangd and other editor tools can find the headers, such as `"http/request.h"`.

---

## 10. Inspecting and debugging the server

### With curl

| Command | What it shows |
| --- | --- |
| `curl -i http://localhost:8080/index.html` | The status line, the headers and the body. |
| `curl -s -D - -o /dev/null http://localhost:8080/index.html` | Only the headers. |
| `curl -i http://localhost:8080/missing.html` | The 404 response and its JSON body. |
| `curl -i -X DELETE http://localhost:8080/index.html` | `405 Method Not Allowed` with `Allow: GET, HEAD`. The console logs `DELETE /index.html -> 405 Method Not Allowed`. |
| `curl --path-as-is http://localhost:8080//etc/hostname` | Shows that absolute paths are blocked: 404, and the console logs `Blocked //etc/hostname: outside the document root`. |
| `curl -i http://localhost:8080/pages` | A directory: 404, and the console logs `Can't open /pages: Is a directory`. |

### Raw requests with netcat

netcat lets you type the request bytes yourself, which is useful for testing requests that a browser would never send:

```bash
printf 'GET /index.html HTTP/1.1\r\nHost: localhost\r\n\r\n' | nc -q 2 localhost 8080
printf 'HEAD /index.html HTTP/1.1\r\n\r\n' | nc -q 2 localhost 8080   # the head of GET, no body
printf 'HELLO\r\n\r\n' | nc -q 2 localhost 8080                       # malformed request line, returns 501
```

### With the tests

`make test` builds one test program per module and runs them all from the project root. Without the compiler lines, a run looks like this:

```text
$ make test
tests/test_connection.c: 18 checks, 0 failed
tests/test_log.c: 6 checks, 0 failed
tests/test_method.c: 22 checks, 0 failed
tests/test_mime.c: 19 checks, 0 failed
tests/test_request.c: 44 checks, 0 failed
tests/test_response.c: 25 checks, 0 failed
tests/test_router.c: 34 checks, 0 failed
tests/test_static_files.c: 102 checks, 0 failed
tests/test_status.c: 14 checks, 0 failed
Todos los tests pasaron
```

The last line comes from the Makefile, which is written in Spanish. Each program covers one module:

| Program | Module | What it checks |
| --- | --- | --- |
| [tests/test_request.c](tests/test_request.c) | `http/request.c` | Every row of the [parsing results](#parsing-results) table, a bare `\n` line ending, a request line hidden in the headers, and paths of `HTTP_PATH_MAX - 1` and `HTTP_PATH_MAX` bytes. |
| [tests/test_method.c](tests/test_method.c) | `http/method.c` | Each method name to its value and back, `"GETX"` and `"GE"` (no match), and case-sensitivity. |
| [tests/test_status.c](tests/test_status.c) | `http/status.c` | The reason phrase of each status code, and `"Unknown"` for a number outside the enum. |
| [tests/test_mime.c](tests/test_mime.c) | `http/mime.c` | Every row of the [MIME detection](#mime-detection) table, and the `Content-Type` string of each type. |
| [tests/test_response.c](tests/test_response.c) | `http/response.c` | The exact bytes of the [example response](#example-building-a-response), the 121-byte head of a 404, the server name parameter, a buffer one byte too small, the header limit, and that releasing a response closes its file. |
| [tests/test_log.c](tests/test_log.c) | `util/log.c` | The line format, and that `INFO` goes to stdout and `ERROR` to stderr. It points file descriptor 1 or 2 at a temporary file while it calls the log. |
| [tests/test_static_files.c](tests/test_static_files.c) | `handlers/static_files.c` | Serves `tests/fixtures/site`: each file with its type, size, body and `Server-Token`. 404 for missing files, directories, `GET /` and blocked paths, roots with and without a final `/`. |
| [tests/test_router.c](tests/test_router.c) | `server/router.c` | `GET` and `HEAD` reach the file handler. The other known methods get 405 with `Allow: GET, HEAD`. Unknown methods and malformed lines get 501. |
| [tests/test_connection.c](tests/test_connection.c) | `server/connection.c` | Whole requests through a `socketpair()`, without a port: the bytes of a 200, `HEAD` getting exactly the head of `GET`, 405 and 501, a client that sends nothing, and a request of exactly `REQUEST_MAX_BYTES` bytes, read whole, while one byte more is cut. |

**No test library.** [tests/test.h](tests/test.h) has three macros: `CHECK(condition)`, `CHECK_INT(actual, expected)` and `CHECK_STR(actual, expected)`. A failed check prints its file and line, the value it got and the value it expected, with `\r` and `\n` made visible, and the program goes on, so one run shows every failure. Each program ends with `return TEST_REPORT();`, which prints the summary line and returns 1 if a check failed.

**Parameters make the code testable.** `static_files_handle()` gets its folder as a parameter, so its test serves `tests/fixtures/site` and not `bin/`. `http_response_write_head()` gets the server name, so its test passes `"TestServer/2.0"` and finds it in the head. `connection_handle()` gets a socket, any socket, so its test passes one end of a `socketpair()`.

**What a failure looks like.** With `Connection: keep-alive` instead of `close` in `response.c`, `make test` prints the one-line summary of each program that passes, and everything `test_response` wrote:

```text
tests/test_response.c:50: FAILED: length is 153, expected 148
tests/test_response.c:51: FAILED: head is "HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=UTF-8\r\nContent-Length: 25\r\nConnection: keep-alive\r\nServer: AWetServerV1.0\r\nCache-Control: no-store\r\n\r\n", expected "HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=UTF-8\r\nContent-Length: 25\r\nConnection: close\r\nServer: AWetServerV1.0\r\nCache-Control: no-store\r\n\r\n"
tests/test_response.c:72: FAILED: http_response_write_head(&response, "AWetServerV1.0", head, sizeof(head)) is 126, expected 121
tests/test_response.c:83: FAILED: http_response_write_head(&response, "AWetServerV1.0", head, head_length + 1) is 0, expected 148
tests/test_response.c: 25 checks, 4 failed
```

**The tests catch real bugs.** Each of these bugs was put into the code on purpose, one at a time, and `make test` failed every time:

| Bug | Caught by |
| --- | --- |
| `Connection: keep-alive` instead of `close` | `test_response.c` |
| `"Not found"` instead of `"Not Found"` | `test_status.c`, `test_connection.c` |
| `"GETX"` parsed as `GET` | `test_method.c` |
| The first character of the path always dropped | `test_request.c` |
| The first dot of the path used, not the last | `test_mime.c` |
| Directories served as files | `test_static_files.c`, `test_connection.c` |
| Only `"/.."` blocked, not `".."` | `test_static_files.c` |
| A 405 without its `Allow` header | `test_router.c`, `test_connection.c` |
| The request buffer one byte short | `test_connection.c` |
| `HEAD` sent with its body | `test_connection.c` |
| The level in the log not padded | `test_log.c` |

**Not covered.** `net/tcp_server.c` (opening a port), `signals.c` and `main.c` (stopping with `Ctrl+C`) and the client timeout, which takes 5 seconds, are checked by hand with the tools in this section. `net/socket_io.c` is covered through `test_connection.c`.

**Run one program.** From the project root: `make build/tests/test_router && ./build/tests/test_router`. It also prints the log lines of the server, because the handler and `connection.c` log each request. `make test` shows them only when a program fails.

**Add a test.** Write `tests/test_<module>.c` with a `main()` that calls your test functions and returns `TEST_REPORT()`. The Makefile finds it by itself. Keep each program in one `.c` file: the counters in `test.h` are `static`.

### With strace

See [What the operating system sees](#what-the-operating-system-sees) for a full example.

### With gdb

The Makefile compiles with `-g`, so you can stop the server in the middle of a request and step through it. The backtrace shows the layers at work: `main()` calls `connection_handle()`, which calls `router_handle()`, which calls the handler of the matching route, `serve_document_root()`. That one passes the folder from `config.h` to `static_files_handle()`: frame `#0` shows `root="."`. Note that the handler gets the folder, the request and the response, not the socket. The memory addresses in your session will differ:

```text
$ cd bin
$ gdb -q ./server
(gdb) break static_files_handle
Breakpoint 1 at 0x36bc: file src/handlers/static_files.c, line 62.
(gdb) run
14:08:00 INFO  Serving files from /home/you/nano-server-c/bin
14:08:00 INFO  Listening on http://localhost:8080
                                  ← from another terminal: curl http://localhost:8080/index.html
Breakpoint 1, static_files_handle (root=0x555555559020 ".", request=0x7fffffffb550, response=0x7fffffffb3e0) at src/handlers/static_files.c:62
62      void static_files_handle(const char *root, const HttpRequest *request, HttpResponse *response) {
(gdb) next
63          const char *path = request->path;
(gdb) next
68          if (path[0] == '/' || strstr(path, "..") != NULL) {
(gdb) bt
#0  static_files_handle (root=0x555555559020 ".", request=0x7fffffffb550, response=0x7fffffffb3e0) at src/handlers/static_files.c:68
#1  0x0000555555556974 in serve_document_root (request=0x7fffffffb550, response=0x7fffffffb3e0) at src/server/router.c:26
#2  0x0000555555556ba5 in router_handle (request=0x7fffffffb550, response=0x7fffffffb3e0) at src/server/router.c:94
#3  0x0000555555557014 in connection_handle (client_fd=4) at src/server/connection.c:117
#4  0x00005555555573c9 in main () at src/main.c:60
(gdb) continue
```

---

## 11. Extending the server

Each recipe below is a **suggested change** that is not in the repository yet. Thanks to the layers, each one touches only one or two files.

### Add a MIME type

For JavaScript, add a value to the enum, its string and its extension:

```c
// include/http/mime.h
typedef enum {
    MIME_TEXT_HTML,
    MIME_TEXT_CSS,
    MIME_TEXT_PLAIN,
    MIME_APPLICATION_JSON,
    MIME_IMAGE_PNG,
    MIME_TEXT_JAVASCRIPT
} MimeType;

// src/http/mime.c, in the EXTENSIONS table
{ ".js", MIME_TEXT_JAVASCRIPT },

// src/http/mime.c, inside mime_type_string()
case MIME_TEXT_JAVASCRIPT: return "text/javascript; charset=UTF-8";
```

If you forget the `case`, the compiler warns: `enumeration value 'MIME_TEXT_JAVASCRIPT' not handled in switch`. An extension for a type that already exists, such as `.txt`, only needs the table row.

### Serve `index.html` for `/`

At the start of `static_files_handle()`, replace its first line:

```c
// src/handlers/static_files.c
const char *path = (request->path[0] == '\0') ? "index.html" : request->path;
```

### Ignore the query string

In `connection_handle()`, after `http_request_parse()` (the file also needs `#include <string.h>`):

```c
// src/server/connection.c
char *query = strchr(request.path, '?');
if (query != NULL) {
    *query = '\0'; // "index.html?v=1" becomes "index.html"
}
```

### Answer `403` for unsafe paths

`static_files_handle()` already rejects absolute paths and `..` segments before it touches the disk, but it answers `404 Not Found`, as if the file didn't exist. To say `403 Forbidden` instead, fill a different response. `HTTP_STATUS_FORBIDDEN` already has its reason phrase:

```c
// src/handlers/static_files.c
static void forbidden(HttpResponse *response) {
    http_response_init(response, HTTP_STATUS_FORBIDDEN, MIME_APPLICATION_JSON);
    http_response_set_text(response, "{\"Error 403\": \"Forbidden.\"}");
}

    // in static_files_handle(), in the path check at the top:
    if (path[0] == '/' || strstr(path, "..") != NULL) {
        forbidden(response);
        return;
    }
```

### Add a route that isn't a file

A route that answers from code, such as `/health`, is a new handler: an `HttpHandler` that gets the request and fills the response, like `serve_document_root()`. Write it in its own module, then add a row to the route table. Nothing else changes: `connection.c` sends the response, and `HEAD`, 405 and 501 work for the new path too.

```c
// include/handlers/health.h
#include "handlers/handler.h"
void health_handle(const HttpRequest *request, HttpResponse *response);

// src/handlers/health.c
#include "handlers/health.h"

void health_handle(const HttpRequest *request, HttpResponse *response) {
    (void)request;
    http_response_init(response, HTTP_STATUS_OK, MIME_APPLICATION_JSON);
    http_response_set_text(response, "{\"status\": \"ok\"}");
}

// src/server/router.c: include "handlers/health.h", and add the rows
// before the ANY_PATH rows, which would match "health" first
static const Route ROUTES[] = {
    { HTTP_METHOD_GET,  "health", health_handle },
    { HTTP_METHOD_HEAD, "health", health_handle },
    { HTTP_METHOD_GET,  ANY_PATH, serve_document_root },
    { HTTP_METHOD_HEAD, ANY_PATH, serve_document_root },
};
```

The Makefile finds the new `.c` file by itself. A `tests/test_health.c` next to the others is found by itself too.

### Handle several clients at once

The server is iterative: one slow client blocks everyone else. All the per-client work is inside `connection_handle()`, so only the loop in `main.c` has to change. The usual next steps, from simplest to most scalable:

1. **`fork()` per connection.** The child process calls `connection_handle()`, closes the socket and exits, while the parent closes its copy of the socket and goes back to `accept()`.
2. **One thread per connection** with `pthread_create()`, passing the client socket to a thread that calls `connection_handle()`. Threads share memory, so the `static` buffer of `allowed_methods()` in `router.c` must first become per-thread (`_Thread_local`) or move into the response.
3. **An event loop** with `poll()` or `epoll()`, where a single thread serves many non-blocking sockets. This one changes the handlers too, because a request may arrive in pieces.

---

## 12. Known issues

The tests check today's behavior, these issues included: `test_router.c` expects 405 for `OPTIONS` and 501 for a malformed line, and `test_request.c` keeps the query string in the path. Fixing one of these issues means changing its test too.

| Issue | Location | Effect | Fix |
| --- | --- | --- | --- |
| Unsafe paths get 404 | [src/handlers/static_files.c:68](src/handlers/static_files.c#L68) | `GET /../src/main.c` is blocked, but answered as if the file didn't exist. | [Answer `403` for unsafe paths](#answer-403-for-unsafe-paths). |
| Malformed request lines get 501 | [src/server/router.c:100](src/server/router.c#L100) | `HELLO` should get `400 Bad Request`: the parser leaves the method `UNKNOWN`, so it looks like an unknown method. | Make `http_request_parse()` return whether the line was valid, and answer 400 in `connection_handle()` when it wasn't. |
| `OPTIONS` gets 405 | [src/server/router.c:31](src/server/router.c#L31) | `OPTIONS` should list the allowed methods with a `204` or `200`, not an error. | Add an `OPTIONS` handler that fills `Allow`. |
| Query strings are part of the path | [src/http/request.c:14](src/http/request.c#L14) | `index.html?v=1` returns 404. | [Ignore the query string](#ignore-the-query-string). |
| Only one `recv()` per request | [src/server/connection.c:94](src/server/connection.c#L94) | A request split across TCP packets, or larger than `REQUEST_MAX_BYTES` (4 KB), is cut. If the rest arrives, it stays unread, and closing the socket then makes the kernel reset the connection, which can cut the response the client is still reading. | Keep receiving until the empty line `\r\n\r\n`. |
| The log prints the path as the client sent it | [src/server/connection.c:125](src/server/connection.c#L125) | A path can hold control characters, such as the escape sequences that change colors or move the cursor of a terminal, and they reach the console as they are. | Replace bytes below `0x20` and `0x7F` with `?` before logging the path. |
| `bin/server` tracked by git | [.gitignore](.gitignore) | Every rebuild changes a tracked file. | Add `bin/server` to `.gitignore` and run `git rm --cached bin/server`. |
