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
6. [Request handling: `handlers/`](#6-request-handling-handlers)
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
| Content | Static files only, read from the server's current working directory. |
| Request handling | Every request is treated as a file download, whatever its method. |
| Dependencies | The C standard library and POSIX sockets. Nothing else. |

### Layers

The code is split into four layers. Each one has a single job and only calls the layers below it, never the ones above:

| Layer | Folder | Job | Knows about |
| --- | --- | --- | --- |
| Program | `src/main.c`, `src/signals.c` | Starts the server, runs the accept loop, stops on `Ctrl+C`. | Everything below |
| Handlers | `src/handlers/` | Decides what to answer: here, a file from disk or a 404. | HTTP and sockets |
| HTTP | `src/http/` | The protocol: methods, status codes, MIME types, parsing requests, writing responses. | Sockets, only to send a finished response |
| Network | `src/net/` | TCP sockets: open, accept, receive, send. | Nothing: no HTTP at all |

Because the layers only depend downwards, you can read and change one without the others. For example, `http/request.c` only reads memory, so you can test it without a network, and `net/tcp_server.c` could serve any protocol.

### Modules

```mermaid
graph TD
    subgraph program["Program"]
        main["main.c<br/>accept loop"]
        signals["signals.c<br/>Ctrl+C, SIGTERM, SIGPIPE"]
    end
    subgraph handlers["handlers/"]
        connection["connection.c<br/>one client"]
        files["static_files.c<br/>a file or 404"]
    end
    subgraph http["http/"]
        request["request.c<br/>parse the request line"]
        method["method.c<br/>GET ⇄ HTTP_METHOD_GET"]
        response["response.c<br/>build, write and send"]
        status["status.c<br/>404 → Not Found"]
        mime["mime.c<br/>.css → text/css"]
    end
    subgraph net["net/"]
        tcp["tcp_server.c<br/>open, accept, close"]
        io["socket_io.c<br/>receive, send all"]
    end

    main --> signals
    main --> tcp
    main --> connection
    connection --> io
    connection --> request
    connection --> files
    request --> method
    files --> response
    files --> mime
    files --> io
    response --> status
    response --> mime
    response --> io
```

Every arrow is a function call, and every arrow points down or stays inside a layer.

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
| [src/http/response.c](src/http/response.c) | [include/http/response.h](include/http/response.h) | The `HttpResponse` model, writing its head into a buffer, and sending it. | Only `http_response_send()` |
| [src/handlers/connection.c](src/handlers/connection.c) | [include/handlers/connection.h](include/handlers/connection.h) | Serves one client: receive, parse, log, respond. | Yes |
| [src/handlers/static_files.c](src/handlers/static_files.c) | [include/handlers/static_files.h](include/handlers/static_files.h) | Answers with a file from disk, or with 404. | Yes |
| none | [include/config.h](include/config.h) | Every setting: port, buffer size, server name and limits. | No |

### Naming conventions

- **Files and folders** match the layers: `include/http/request.h` declares what `src/http/request.c` defines.
- **Public functions** start with the name of their module: `tcp_server_open()`, `http_request_parse()`, `static_files_serve()`. When you see a call, you know which file to open.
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
    participant N as connection.c
    participant R as http/request.c
    participant F as static_files.c
    participant H as http/response.c
    participant D as Disk

    M->>M: tcp_server_open(8080)
    C->>M: TCP connect, returned by tcp_server_accept()
    M->>N: connection_handle(fd)
    N->>N: socket_set_timeout(fd, 5 s)
    C->>N: GET /styles.css HTTP/1.1, read by socket_receive_text()
    N->>R: http_request_parse(buffer, &request)
    R-->>N: method = GET, path = "styles.css"
    N->>F: static_files_serve(fd, "styles.css")
    F->>D: fopen(), the only open of the file
    F->>D: file_size(): fseek(), ftell(), rewind()
    F->>H: http_response_init(), set_content_length(), add_header()
    F->>H: http_response_send()
    H->>C: send() status line and headers
    loop until the whole file is sent
        F->>D: fread() up to 4 KB
        F->>C: socket_send_all() the chunk
    end
    F->>D: fclose()
    F-->>N: return
    N-->>M: return
    M->>C: close(fd)
```

### Main loop

[src/main.c](src/main.c) is short enough to read in one go. It only connects the modules, so the whole life of the server is visible in one place:

```c
int main(void) {
    signals_setup();

    TcpServer server;
    if (tcp_server_open(&server, SERVER_PORT, LISTEN_BACKLOG) != 0) {
        return EXIT_FAILURE;
    }
    printf("Server initialized on port %d\n\n", SERVER_PORT);

    // One client at a time: accept, answer, close, repeat
    while (!signals_stop_requested()) {
        printf("Listening for connections...\n");

        int client_fd = tcp_server_accept(&server);
        if (client_fd < 0) {
            continue; // Ctrl+C or a failed accept(): check the stop flag again
        }

        connection_handle(client_fd);
        close(client_fd);
    }

    printf("\nShutting down...\n");
    tcp_server_close(&server);
    printf("Server socket closed.\n");

    return EXIT_SUCCESS;
}
```

The same loop as a flowchart:

```mermaid
flowchart TD
    A(["start"]) --> S["signals_setup()<br/>SIGINT, SIGTERM, SIGPIPE"]
    S --> B{"tcp_server_open(8080)<br/>socket, setsockopt, bind, listen"}
    B -- "-1" --> X1(["exit 1"])
    B -- "0" --> R{"signals_stop_requested()?"}
    R -- "no" --> C["print 'Listening for connections...'"]
    C --> D{"tcp_server_accept()"}
    D -- "-1: Ctrl+C or an error" --> R
    D -- "client fd" --> H["connection_handle(fd)<br/>receive, parse, log, respond"]
    H --> J["close(fd)"]
    J --> R
    R -- "yes" --> Z["tcp_server_close()"]
    Z --> X(["exit 0"])
```

The socket has a clear owner: `main()` accepts the client, so `main()` closes it. `connection_handle()` only uses it. See [Stopping the server](#stopping-the-server) for how `Ctrl+C` gets the loop to end.

### What the console shows

Each step prints a line, so the console log follows the request:

```text
Server initialized on port 8080          ← tcp_server_open() succeeded

Listening for connections...             ← waiting in tcp_server_accept()
Request Method: GET                      ← connection.c, after http_request_parse()
Request Path: styles.css
Reading file: styles.css                 ← static_files_serve() starts
File styles.css sent.                    ← last chunk sent
Listening for connections...             ← back to accept()
^C
Shutting down...                         ← Ctrl+C interrupted accept()
Server socket closed.                    ← tcp_server_close()
```

### What the operating system sees

`strace` lists every system call the server makes. This is the trace for one `curl http://localhost:8080/styles.css` followed by `Ctrl+C`, filtered to the interesting calls. Memory addresses will differ on your machine:

```bash
cd bin
strace -e trace=rt_sigaction,socket,setsockopt,bind,listen,accept,recvfrom,sendto,openat,close ./server
```

```text
rt_sigaction(SIGINT, {sa_handler=0x55da657fb80c, sa_mask=[], sa_flags=SA_RESTORER, sa_restorer=0x7708a4645330}, NULL, 8) = 0
rt_sigaction(SIGTERM, {sa_handler=0x55da657fb80c, sa_mask=[], sa_flags=SA_RESTORER, sa_restorer=0x7708a4645330}, NULL, 8) = 0
rt_sigaction(SIGPIPE, {sa_handler=SIG_IGN, sa_mask=[PIPE], sa_flags=SA_RESTORER|SA_RESTART, sa_restorer=0x7708a4645330}, {sa_handler=SIG_DFL, sa_mask=[], sa_flags=0}, 8) = 0
socket(AF_INET, SOCK_STREAM, IPPROTO_IP) = 3
setsockopt(3, SOL_SOCKET, SO_REUSEADDR, [1], 4) = 0
bind(3, {sa_family=AF_INET, sin_port=htons(8080), sin_addr=inet_addr("0.0.0.0")}, 16) = 0
listen(3, 3)                            = 0
accept(3, NULL, NULL)                   = 4
setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\5\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0
setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\5\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0
recvfrom(4, "GET /styles.css HTTP/1.1\r\nHost: "..., 4095, 0, NULL, NULL) = 87
openat(AT_FDCWD, "styles.css", O_RDONLY) = 5
sendto(4, "HTTP/1.1 200 OK\r\nContent-Type: t"..., 149, 0, NULL, 0) = 149
sendto(4, "/* ============================="..., 4096, 0, NULL, 0) = 4096
sendto(4, "\n    border: 8px ridge var(--sto"..., 4096, 0, NULL, 0) = 4096
sendto(4, "    overflow-x: auto;\n    overfl"..., 4096, 0, NULL, 0) = 4096
sendto(4, "r: 3px inset var(--stone);\n    c"..., 3855, 0, NULL, 0) = 3855
close(5)                                = 0
close(4)                                = 0
accept(3, NULL, NULL)                   = ? ERESTARTSYS (To be restarted if SA_RESTART is set)
--- SIGINT {si_signo=SIGINT, si_code=SI_USER, si_pid=3048744, si_uid=1000} ---
close(3)                                = 0
+++ exited with 0 +++
```

How to read it:

- The three `rt_sigaction` calls come from `signals_setup()`. `SIGINT` and `SIGTERM` get a handler **without** `SA_RESTART`, and `SIGPIPE` is ignored (`SIG_IGN`). See [Stopping the server](#stopping-the-server).
- **fd 3** is the listening socket and **fd 4** is the connection with this client. See [Listening socket and connected socket](#listening-socket-and-connected-socket).
- `setsockopt(..., SO_REUSEADDR, ...)` lets the server bind the port again right after a restart.
- `accept(3, NULL, NULL)`: the server doesn't ask for the client's address, because it doesn't use it.
- The two `setsockopt` calls on fd 4 come from `socket_set_timeout()`: a 16-byte `struct timeval` of 5 seconds, one for receiving and one for sending. On 64-bit Linux `SO_RCVTIMEO` and `SO_SNDTIMEO` are the options that strace names `_OLD`. The `_NEW` ones exist for 32-bit systems.
- `recv()` and `send()` show up as `recvfrom` and `sendto` because glibc implements them with those system calls.
- `recvfrom` asks for at most 4095 bytes: `BUFFER_SIZE - 1`, which leaves room for the `'\0'` terminator.
- The file is opened **once** (fd 5) and the same `FILE *` is used to measure it and to read it.
- The headers go out in one 149-byte `sendto`. The body follows in 4 KB chunks: 3 × 4,096 + 3,855 = 16,143 bytes, the size of `styles.css`.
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
| `int tcp_server_open(TcpServer *server, int port, int backlog)` | `0`, or `-1` after printing the error | Creates, configures, binds and starts the listening socket. |
| `int tcp_server_accept(const TcpServer *server)` | The client's socket, or `-1` | Waits for the next client. Stays quiet when `Ctrl+C` interrupted the wait (`EINTR`). |
| `void tcp_server_close(TcpServer *server)` | nothing | Closes the listening socket and sets `socket_fd` to `-1`. |

`tcp_server_open()` runs these steps:

| Step | Call | What it does |
| --- | --- | --- |
| 1 | `socket(AF_INET, SOCK_STREAM, 0)` | Creates an IPv4 TCP socket. Returns `-1` on failure. |
| 2 | `setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, ...)` | Allows binding the port while connections from a previous run are still in `TIME_WAIT`. See [Stopping the server](#stopping-the-server). |
| 3 | Fills a `sockaddr_in` | `INADDR_ANY` means all network interfaces (`0.0.0.0`). `htons(port)` converts the port to network byte order. |
| 4 | `bind()` | Attaches the socket to the port. Fails if another process is listening on it. |
| 5 | `listen(fd, LISTEN_BACKLOG)` | Marks the socket as passive. The kernel queues up to 3 connections while the server is busy with another client. |

If a step fails, the function prints the error with `perror()`, closes the half-built socket and returns `-1`. It doesn't call `exit()`: deciding to stop the program is the job of `main()`, which returns `EXIT_FAILURE`.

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
    M->>M: print 'Server socket closed.', return 0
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
    char path[BUFFER_SIZE]; // without its leading '/'; empty for "GET /" and malformed lines
} HttpRequest;
```

The path is copied into the struct itself, so an `HttpRequest` owns all its data: there is no `malloc()` and nothing to free. The request itself is never larger than `BUFFER_SIZE`, so the path always fits.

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

These results come from calling `http_request_parse()` directly:

| Request line | `method` | `path` | Notes |
| --- | --- | --- | --- |
| `GET /index.html HTTP/1.1` | `GET` | `"index.html"` | |
| `GET /pages/status.html HTTP/1.1` | `GET` | `"pages/status.html"` | |
| `POST /index.html HTTP/1.1` | `POST` | `"index.html"` | Served like a GET. |
| `DELETE /index.html HTTP/1.1` | `DELETE` | `"index.html"` | Served like a GET. |
| `get /index.html HTTP/1.1` | `UNKNOWN` | `"index.html"` | Methods are case-sensitive. Served like a GET. |
| `GET / HTTP/1.1` | `GET` | `""` | An empty path. `fopen("")` fails, so the response is 404. |
| `GET /index.html?v=1 HTTP/1.1` | `GET` | `"index.html?v=1"` | The query string becomes part of the file name. |
| `GET //etc/passwd HTTP/1.1` | `GET` | `"/etc/passwd"` | ⚠️ An absolute path. See [Known issues](#12-known-issues). |
| `GET index.html HTTP/1.1` | `GET` | `"index.html"` | No leading `/`: nothing is skipped. |
| `GET /notes.txt` | `GET` | `"notes.txt"` | No HTTP version: the path ends with the line. |
| `GET ` | `GET` | `""` | Nothing after the space. |
| `HELLO` | `UNKNOWN` | `""` | No space, so the line is malformed. |

The parser never reads outside the request line, whatever the input. It works with lengths instead of looking for `'\0'`, and it checks that a `/` is really there before skipping it.

---

## 5. Response building: `http/response.c`

### Status codes

[src/http/status.c](src/http/status.c) has one `case` per status. The `switch` has no `default`, so if you add a value to the enum and forget its phrase, `-Wall` warns you.

| Enum value | Code | `http_status_reason()` | Sent by the server |
| --- | --- | --- | --- |
| `HTTP_STATUS_OK` | 200 | `"OK"` | ✅ |
| `HTTP_STATUS_CREATED` | 201 | `"Created"` | |
| `HTTP_STATUS_BAD_REQUEST` | 400 | `"Bad Request"` | |
| `HTTP_STATUS_UNAUTHORIZED` | 401 | `"Unauthorized"` | |
| `HTTP_STATUS_FORBIDDEN` | 403 | `"Forbidden"` | |
| `HTTP_STATUS_NOT_FOUND` | 404 | `"Not Found"` | ✅ |
| `HTTP_STATUS_INTERNAL_ERROR` | 500 | `"Internal Server Error"` | |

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

typedef struct {
    HttpStatus status;
    MimeType content_type;
    size_t content_length;                    // value of the Content-Length header

    HttpHeader headers[RESPONSE_MAX_HEADERS]; // custom headers, in the order they were added
    size_t header_count;

    const char *body;                         // in-memory body, or NULL when the caller sends the body itself
} HttpResponse;
```

`http_response_add_header()` and `http_response_set_body()` store **pointers** and don't copy the strings. The strings must stay valid until the response has been sent. String literals always meet this requirement.

### Response functions

| Function | Purpose |
| --- | --- |
| `http_response_init(res, status, type)` | Sets the status and the content type, and clears the headers, the body and the length. |
| `http_response_add_header(res, name, value)` | Adds a custom header. After `RESPONSE_MAX_HEADERS` (20) headers, new ones are ignored. |
| `http_response_set_body(res, body)` | Sets an in-memory text body. The length is computed with `strlen()`. |
| `http_response_set_content_length(res, length)` | Sets `Content-Length` for a body that the caller sends itself, such as a file. |
| `http_response_write_head(res, buffer, size)` | Writes the status line, the headers and the empty line into `buffer`. Returns the number of bytes, or `0` if they don't fit. Only touches memory. |
| `http_response_send(fd, res)` | Writes the head, sends it, then sends the in-memory body if there is one. Returns `0` or `-1`. |

### Example: building a response

```c
HttpResponse response;

http_response_init(&response, HTTP_STATUS_OK, MIME_TEXT_PLAIN);
http_response_add_header(&response, "Cache-Control", "no-store");
http_response_set_body(&response, "Hello from Nano Server C\n");

http_response_send(client_fd, &response);
```

The bytes it sends (every line ends in `\r\n`):

```text
HTTP/1.1 200 OK
Content-Type: text/plain; charset=UTF-8
Content-Length: 25
Connection: close
Server: AWetServerV1.0
Cache-Control: no-store

Hello from Nano Server C
```

### Two ways to send a body

```text
 In-memory body (the 404 response)              Streamed body (files)
 ─────────────────────────────────              ─────────────────────
 http_response_set_body(&res, json)             http_response_set_content_length(&res, size)
                                                  (body stays NULL)
 http_response_send() sends the head,           http_response_send() sends the head only
   then the body                                send_file_body() sends the file in 4 KB chunks

 The body is a string in memory                 The body can be of any size
 Text only (the length comes from strlen)       Works for binary files
```

In both cases the head goes out first, in one `send()`. For the 404 response that is a 121-byte head followed by the 32-byte JSON body.

### Writing the head

`http_response_write_head()` builds the head with a small `TextBuffer`: a buffer, its size, how much is used so far, and an `overflow` flag. Each `text_append()` call writes one line with `vsnprintf()` right after the previous one:

```c
TextBuffer head = { .data = buffer, .size = size, .length = 0, .overflow = false };

text_append(&head, "HTTP/1.1 %d %s\r\n", ...);       // status line
text_append(&head, "Content-Type: %s\r\n", ...);     // headers that every response has
text_append(&head, "Content-Length: %zu\r\n", ...);
text_append(&head, "Connection: close\r\n");
text_append(&head, "Server: %s\r\n", SERVER_NAME);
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

**Why the `overflow` flag matters.** `vsnprintf()` returns the length the text **needed**, which can be more than it wrote. If the code simply added that number, a head longer than the buffer would move `length` past the end, and `size - length` would wrap around to a huge `size_t`, so the next write would run past the buffer. `text_append()` compares the result with the space left. When the text doesn't fit, it sets `overflow`, and every later call does nothing. The caller gets `0` and `http_response_send()` reports `Response head doesn't fit in 4096 bytes` instead of sending a broken head.

---

## 6. Request handling: `handlers/`

### `connection_handle()`

[src/handlers/connection.c](src/handlers/connection.c) serves one client in four steps:

```mermaid
flowchart TD
    A["connection_handle(fd)"] --> T{"socket_set_timeout()<br/>CLIENT_TIMEOUT_SECONDS"}
    T -- "-1" --> X["perror('Error setting the client timeout')"]
    T -- "0" --> B{"socket_receive_text()"}
    B -- "-1" --> E["perror('Error reading request')"]
    B -- "0" --> F["print 'Client closed connection'"]
    B -- "n bytes" --> P["http_request_parse()"]
    P --> L["log_request()<br/>method and path"]
    L --> S["static_files_serve(fd, path)"]
    X --> Z
    E --> Z(["return: main() closes the socket"])
    F --> Z
    S --> Z
```

It is the only place that decides what to answer. Today every request goes to `static_files_serve()`, whatever its method. If the server learns new tricks, such as a `/health` route or a different answer to `HEAD`, this is where they go. See [Extending the server](#11-extending-the-server).

### `static_files_serve()`

```mermaid
flowchart TD
    A["static_files_serve(fd, path)"] --> B{"fopen(path)"}
    B -- "NULL" --> C["send_not_found()<br/>404 with a JSON body"]
    C --> Z(["return"])
    B -- "FILE *" --> H{"send_file_head()<br/>200, MIME type, size, Server-Token"}
    H -- "0" --> I{"send_file_body()<br/>4 KB chunks"}
    H -- "-1" --> K
    I -- "0" --> J["fclose()<br/>log 'File ... sent.'"]
    I -- "-1, send failed" --> K["fclose()<br/>log 'File ... was not fully sent.'"]
    J --> Z
    K --> Z
```

The file is opened **once**, and the same `FILE *` goes to every helper. It can't disappear between checking that it exists and reading it.

| Function | Purpose |
| --- | --- |
| `void static_files_serve(int client_fd, const char *path)` | Public. Sends a whole HTTP response for a file, or a 404 if it can't be opened. |
| `static long file_size(FILE *file)` | Seeks to the end, reads the position with `ftell()`, and rewinds. |
| `static void send_not_found(int client_fd)` | Builds and sends the 404 response. |
| `static int send_file_head(int client_fd, const char *path, FILE *file)` | Builds and sends the 200 head: MIME type, `Content-Length` and the `Server-Token` demo header. |
| `static int send_file_body(int client_fd, FILE *file)` | Sends the file in `BUFFER_SIZE` chunks. Returns `0` when the whole file was sent, or `-1` as soon as a send fails. |

### From URL path to file

Paths are resolved against the server's **current working directory**, so the result depends on where you start the server:

| Server started in | Request | File opened | Result |
| --- | --- | --- | --- |
| `bin/` | `GET /index.html` | `bin/index.html` | 200 |
| `bin/` | `GET /pages/status.html` | `bin/pages/status.html` | 200 |
| project root | `GET /index.html` | `./index.html` | 404 |
| project root | `GET /bin/index.html` | `bin/index.html` | 200. The demo site uses relative links, so its pages work from here too. |

### MIME detection

`mime_type_from_path()` uses `strrchr(path, '.')` to find the **last** dot in the whole path, then looks the rest of the string up in the `EXTENSIONS` table. The comparison is case-sensitive:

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

Memory use stays at 4 KB whatever the file size. For example, `bin/image_0001.png` is 2,056,264 bytes, so it is sent as 502 full chunks plus a final chunk of 72 bytes: 503 `send()` calls.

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
2. `send_file_body()` checks the result of every `socket_send_all()`. On the first failure it stops reading the file, instead of trying to send the rest of a 2 MB file to a dead socket, and returns `-1`.

The console then shows:

```text
Request Method: GET
Request Path: image_0001.png
Reading file: image_0001.png
Error sending file: Connection reset by peer
File image_0001.png was not fully sent.
Listening for connections...
```

### Notes on the file handling code

- **Directories.** On Linux, `fopen()` succeeds on a directory, `ftell()` reports `LONG_MAX` and `fread()` fails. The client gets `200 OK` with `Content-Length: 9223372036854775807` and an empty body.
- **Every 200 response includes `Server-Token: 987654321`.** It is a demo header with no real purpose, defined as `DEMO_HEADER_NAME` and `DEMO_HEADER_VALUE` at the top of [src/handlers/static_files.c](src/handlers/static_files.c).

---

## 7. Configuration and memory

### `config.h`

Every setting lives in [include/config.h](include/config.h), so the rest of the code has no magic numbers:

| Constant | Value | Used for |
| --- | --- | --- |
| `SERVER_PORT` | `8080` | The port passed to `tcp_server_open()`. |
| `LISTEN_BACKLOG` | `3` | The connection queue passed to `listen()`. |
| `CLIENT_TIMEOUT_SECONDS` | `5` | How long `recv()` and `send()` wait on a client without progress before they give up. See [`socket_io.c`](#socket_ioc). |
| `BUFFER_SIZE` | `4096` | The request buffer, the path in `HttpRequest`, the response head buffer and the file chunk buffer. |
| `SERVER_NAME` | `"AWetServerV1.0"` | The value of the `Server` header. |
| `RESPONSE_MAX_HEADERS` | `20` | The size of the custom header array in `HttpResponse`. |

### Memory per request

| Buffer | Where | Size | Lives until |
| --- | --- | --- | --- |
| `buffer` | `connection_handle()`, stack | 4,096 B | `connection_handle()` returns |
| `request` (`HttpRequest`) | `connection_handle()`, stack | about 4,100 B | `connection_handle()` returns |
| `head` | `http_response_send()`, stack | 4,096 B | The head is sent |
| `chunk` | `send_file_body()`, stack | 4,096 B | The file is sent |
| `FILE` | `fopen()`, inside the C library | Small | `fclose()` |

The server's own code never calls `malloc()`: every buffer lives on the stack and disappears when its function returns, so there is nothing to free and nothing to leak. Valgrind confirms it, with `0 errors` and `0 bytes in use at exit` after a run that includes 404s, directories, malformed requests and an aborted download.

---

## 8. Error handling

| Situation | What the code does | What happens |
| --- | --- | --- |
| Another process is listening on the port | `bind()` fails, `tcp_server_open()` prints the error and returns `-1` | `main()` returns 1 after `Error while trying to bind socket: Address already in use`. Connections left in `TIME_WAIT` by a previous run don't cause this. |
| `accept()` fails | `tcp_server_accept()` prints `Accept failed` and returns `-1` | The loop goes on. |
| `Ctrl+C` or `SIGTERM` | The handler sets the stop flag and `accept()` returns `EINTR` | The loop ends, the listening socket is closed and the process exits with 0. |
| A client connects and closes without sending anything | `recv()` returns 0 | The log shows `Client closed connection`. |
| `recv()` fails | `socket_receive_text()` returns -1 | The log shows `Error reading request` and the reason. |
| A client connects and sends nothing | After `CLIENT_TIMEOUT_SECONDS`, `recv()` fails with `EAGAIN` | The log shows `Error reading request: Resource temporarily unavailable` and the server serves the next client. |
| A client stops reading during a download | After one or two timeouts, `send()` fails with `EAGAIN` | The log shows `Error sending file: Resource temporarily unavailable` and `File ... was not fully sent.` |
| The request line has no space | The parser leaves the method `UNKNOWN` and the path empty, and `fopen("")` fails | 404, and the log shows `Error opening file: No such file or directory`. |
| The file doesn't exist or can't be read | `fopen()` fails | 404 with a JSON body. A missing permission is also reported as 404, not 403. |
| The path is a directory | `fopen()` succeeds, the size is wrong | 200 with an invalid `Content-Length` and no body. |
| The response head doesn't fit in `BUFFER_SIZE` | `http_response_write_head()` returns 0 | Nothing is sent, and the log shows `Response head doesn't fit in 4096 bytes`. |
| The client disconnects during a download | `SIGPIPE` is ignored, so `send()` returns -1 and streaming stops | The log shows `Error sending file: Broken pipe` (or `Connection reset by peer`) and the server serves the next client. |

---

## 9. Build system

```mermaid
flowchart LR
    S["src/**/*.c"] -- "gcc -Iinclude -Wall -Wextra -g -MMD -MP -c" --> O["build/**/*.o"]
    S -. "-MMD -MP" .-> D["build/**/*.d<br/>headers each file uses"]
    O -- "gcc (link)" --> E["bin/server"]
    I["include/**/*.h"] -.->|"listed in the .d files,<br/>so make tracks them"| S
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

| Command | Effect |
| --- | --- |
| `make` | Compiles the sources that changed, or that include a header that changed, and links `bin/server`. |
| `make clean` | Deletes `build/` and `bin/server`. The demo site in `bin/` stays. |

Header tracking in practice: after `touch include/http/mime.h`, `make` recompiles exactly the three files that include it: `http/mime.c`, `http/response.c` and `handlers/static_files.c`.

### Things to watch out for

- **The `-include $(DEPS)` line must stay at the end of the Makefile.** If it came before `all`, the first rule of a `.d` file would become the default target.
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
| `curl -X DELETE http://localhost:8080/index.html` | A file is served anyway. The console logs `Request Method: DELETE`. |
| `curl --path-as-is http://localhost:8080//etc/hostname` | Shows that absolute paths are not blocked. |

### Raw requests with netcat

netcat lets you type the request bytes yourself, which is useful for testing requests that a browser would never send:

```bash
printf 'GET /index.html HTTP/1.1\r\nHost: localhost\r\n\r\n' | nc -q 2 localhost 8080
printf 'HEAD /index.html HTTP/1.1\r\n\r\n' | nc -q 2 localhost 8080   # the body is sent anyway
printf 'HELLO\r\n\r\n' | nc -q 2 localhost 8080                       # malformed request line, returns 404
```

### Testing the parser without a network

`http_request_parse()` only reads memory, so a tiny program can call it directly. The [parsing results](#parsing-results) table was made this way:

```c
// parse_test.c, next to the Makefile
#include <stdio.h>
#include "http/request.h"

int main(void) {
    HttpRequest request;
    http_request_parse("GET /pages/status.html HTTP/1.1\r\n", &request);
    printf("%s \"%s\"\n", http_method_name(request.method), request.path);
    return 0;
}
```

```bash
gcc -Iinclude parse_test.c src/http/request.c src/http/method.c -o parse_test
./parse_test        # prints: GET "pages/status.html"
```

### With strace

See [What the operating system sees](#what-the-operating-system-sees) for a full example.

### With gdb

The Makefile compiles with `-g`, so you can stop the server in the middle of a request and step through it. The backtrace shows the layers at work: `main()` calls `connection_handle()`, which calls `static_files_serve()`. The memory addresses in your session will differ:

```text
$ cd bin
$ gdb -q ./server
(gdb) break static_files_serve
Breakpoint 1 at 0x1d77: file src/handlers/static_files.c, line 59.
(gdb) run
Server initialized on port 8080

Listening for connections...
Request Method: GET
Request Path: index.html
                                  ← from another terminal: curl http://localhost:8080/index.html
Breakpoint 1, static_files_serve (client_fd=4, path=0x7fffffffb994 "index.html") at src/handlers/static_files.c:59
59          printf("Reading file: %s\n", path);
(gdb) next
61          FILE *file = fopen(path, "rb");
(gdb) bt
#0  static_files_serve (client_fd=4, path=0x7fffffffb994 "index.html") at src/handlers/static_files.c:61
#1  0x0000555555555afd in connection_handle (client_fd=4) at src/handlers/connection.c:37
#2  0x0000555555555974 in main () at src/main.c:28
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

In `connection_handle()`, replace the last line:

```c
// src/handlers/connection.c
const char *path = (request.path[0] == '\0') ? "index.html" : request.path;
static_files_serve(client_fd, path);
```

### Ignore the query string

In `connection_handle()`, after `http_request_parse()` (the file also needs `#include <string.h>`):

```c
// src/handlers/connection.c
char *query = strchr(request.path, '?');
if (query != NULL) {
    *query = '\0'; // "index.html?v=1" becomes "index.html"
}
```

### Answer `HEAD` without a body

Give `static_files_serve()` a flag and skip the body when it is false:

```c
// include/handlers/static_files.h and src/handlers/static_files.c
void static_files_serve(int client_fd, const char *path, bool include_body);

    // in static_files_serve():
    int result = send_file_head(client_fd, path, file);
    if (result == 0 && include_body) {
        result = send_file_body(client_fd, file);
    }

// src/handlers/connection.c
static_files_serve(client_fd, request.path, request.method != HTTP_METHOD_HEAD);
```

### Block unsafe paths

Reject absolute paths and `..` segments before you touch the disk, and answer with `403 Forbidden`. This check is strict on purpose: it also rejects harmless names such as `a..b`. `HTTP_STATUS_FORBIDDEN` already has its reason phrase.

```c
// src/handlers/static_files.c (also needs #include <stdbool.h> and <string.h>)
static bool is_safe_path(const char *path) {
    return path[0] != '/'                  // no absolute paths ("GET //etc/passwd")
        && strstr(path, "..") == NULL;     // no parent directories ("GET /../secret")
}

static void send_forbidden(int client_fd) {
    HttpResponse response;
    http_response_init(&response, HTTP_STATUS_FORBIDDEN, MIME_APPLICATION_JSON);
    http_response_set_body(&response, "{\"Error 403\": \"Forbidden.\"}");
    http_response_send(client_fd, &response);
}

    // at the start of static_files_serve(), before fopen():
    if (!is_safe_path(path)) {
        send_forbidden(client_fd);
        return;
    }
```

### Add a route that isn't a file

A route that answers from code, such as `/health`, goes in the handler layer. The HTTP and network layers don't change:

```c
// src/handlers/connection.c (also needs #include <string.h> and "http/response.h")
static void send_health(int client_fd) {
    HttpResponse response;
    http_response_init(&response, HTTP_STATUS_OK, MIME_APPLICATION_JSON);
    http_response_set_body(&response, "{\"status\": \"ok\"}");
    http_response_send(client_fd, &response);
}

    // in connection_handle(), instead of the last line:
    if (strcmp(request.path, "health") == 0) {
        send_health(client_fd);
    } else {
        static_files_serve(client_fd, request.path);
    }
```

When there are several routes, move this choice into its own `handlers/router.c`.

### Handle several clients at once

The server is iterative: one slow client blocks everyone else. All the per-client work is inside `connection_handle()`, so only the loop in `main.c` has to change. The usual next steps, from simplest to most scalable:

1. **`fork()` per connection.** The child process calls `connection_handle()`, closes the socket and exits, while the parent closes its copy of the socket and goes back to `accept()`.
2. **One thread per connection** with `pthread_create()`, passing the client socket to a thread that calls `connection_handle()`.
3. **An event loop** with `poll()` or `epoll()`, where a single thread serves many non-blocking sockets. This one changes the handlers too, because a request may arrive in pieces.

---

## 12. Known issues

| Issue | Location | Effect | Fix |
| --- | --- | --- | --- |
| Paths not sanitized | [src/handlers/static_files.c:61](src/handlers/static_files.c#L61) | Any file the process can read is reachable with `..` or a leading `//`. | [Block unsafe paths](#block-unsafe-paths). |
| `HEAD` responses include the body | [src/handlers/connection.c:37](src/handlers/connection.c#L37) | Breaks the HTTP rules for `HEAD`. | [Skip the body](#answer-head-without-a-body). |
| Malformed request lines get 404 | [src/handlers/connection.c:37](src/handlers/connection.c#L37) | `HELLO` should get `400 Bad Request`. | Make `http_request_parse()` return whether the line was valid, and answer 400 when it wasn't. |
| Query strings are part of the path | [src/http/request.c:14](src/http/request.c#L14) | `index.html?v=1` returns 404. | [Ignore the query string](#ignore-the-query-string). |
| Directories are served as files | [src/handlers/static_files.c:36](src/handlers/static_files.c#L36) | 200 with an invalid `Content-Length`. | Use `fstat(fileno(file), ...)` and check `S_ISREG()`. |
| Only one `recv()` per request | [src/handlers/connection.c:19](src/handlers/connection.c#L19) | A request split across TCP packets, or larger than 4 KB, is cut. | Keep receiving until the empty line `\r\n\r\n`. |
| `bin/server` tracked by git | [.gitignore](.gitignore) | Every rebuild changes a tracked file. | Add `bin/server` to `.gitignore` and run `git rm --cached bin/server`. |
