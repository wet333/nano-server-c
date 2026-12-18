# Nano Server C

A minimal HTTP/1.1 static file server written from scratch in C, using only the C standard library and POSIX sockets.

Nano Server C is a learning project. It shows what a web server does under the hood: it opens a TCP socket, reads raw bytes from a client, parses the HTTP request line and writes a well-formed HTTP response back. The whole server is under 1,200 lines of C, comments included, split into small modules with one job each, and it has no external dependencies.

For a walkthrough of the internals, with diagrams, see the [technical documentation](Docs.md).

## Features

- Serves static files from one folder, `DOCUMENT_ROOT` in `config.h`. By default it is the directory the server is started in.
- Parses the HTTP request line to get the method and the requested path.
- Builds HTTP/1.1 responses with a status line and the `Content-Type`, `Content-Length`, `Connection` and `Server` headers.
- Picks the `Content-Type` from the file extension (HTML, CSS, JSON, PNG and plain text).
- Sends files in 4 KB blocks, so a large file is never loaded fully into memory.
- Returns `404 Not Found` with a JSON body when the requested file doesn't exist.
- Comes with tests: `make test` runs one test program per module, without a test library.

## Quick start

You need Linux or macOS, `gcc` and `make`.

```bash
make          # compiles src/ into bin/server
cd bin
./server      # listens on port 8080
```

Open <http://localhost:8080/index.html> in a browser, or use curl:

```bash
curl -i http://localhost:8080/index.html
```

The `bin/` directory also holds a demo site: the documentation of the server, served by the server itself. Its home page explains the architecture with four diagrams drawn by [Mermaid](https://mermaid.js.org/): the system context, the module dependencies (click a module to see what it calls and what calls it), one request from connect to close, and the main loop. Six more pages cover the HTTP features the server implements (the request line, methods, status codes, headers, content types and streaming a 2 MB file), each with a diagram of its code path and a button that sends a real request and shows the real answer. Mermaid is vendored in `bin/vendor/`, so the site needs no network. All links are relative, so the site also works if you start the server from the project root and open <http://localhost:8080/bin/index.html>.

Press `Ctrl+C` to stop the server. It closes its socket before exiting, and you can start it again right away.

At startup the server logs the folder it serves. Then each request is logged to the console as one line: the method, the path and the answer. A 404 also says why the file couldn't be opened. Errors on the server's side go to stderr with the level `ERROR`.

```text
14:03:20 INFO  Serving files from /home/you/nano-server-c/bin
14:03:20 INFO  Listening on http://localhost:8080
14:03:27 INFO  GET /index.html -> 200 OK
14:03:27 INFO  Can't open /favicon.ico: No such file or directory
14:03:27 INFO  GET /favicon.ico -> 404 Not Found
14:03:31 INFO  POST /index.html -> 405 Method Not Allowed
14:03:40 INFO  Shutting down
14:03:40 INFO  Server stopped
```

Every line is written at once, so `./server > server.log` or `./server | tee server.log` shows it right away.

`make clean` deletes the `build/` directory and `bin/server`. The demo site in `bin/` stays.

## Tests

```bash
make test
```

`make test` builds one test program per module from `tests/` and runs them from the project root. There is no test library: [tests/test.h](tests/test.h) has three small macros. When every check passes, it prints one line per program:

```text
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

When a check fails, the program prints its file and line, the value it got and the value it expected, and `make test` exits with an error. The tests cover the parser, the methods, the status codes, the MIME types, the response head, the log, the file handler (on a small site in `tests/fixtures/site`), the router, and whole requests through `connection.c` over a `socketpair()`, without opening a port. See [the tests in Docs.md](Docs.md#with-the-tests) for what each program checks.

## How it works

```text
  client                                       nano-server-c
    │                                                │  socket() → bind() → listen()
    │  TCP connect to :8080                          │
    │ ─────────────────────────────────────────────▶ │  accept()
    │                                                │
    │  GET /pages/status.html HTTP/1.1               │  recv() up to 4 KB
    │  Host: localhost:8080                          │  parse method and path
    │ ─────────────────────────────────────────────▶ │  "/pages/status.html" → ./pages/status.html
    │                                                │
    │  HTTP/1.1 200 OK                               │  send() status line + headers
    │  Content-Type: text/html; charset=UTF-8        │
    │  Content-Length: 9967                          │
    │  ...                                           │
    │                                                │
    │  <file contents>                               │  send() file in 4 KB chunks
    │ ◀───────────────────────────────────────────── │
    │                                                │  close(), then back to accept()
```

1. **Startup.** `main()` checks that the document root is a folder. Then `tcp_server_open()` creates an IPv4 TCP socket, binds it to port 8080 on all network interfaces and starts listening.
2. **Accept.** The main loop in `main.c` blocks on `tcp_server_accept()` and handles one client at a time.
3. **Read and parse.** `connection_handle()` reads up to 4 KB from the socket, and `http_request_parse()` turns the first line of the request into an `HttpRequest` struct with the method and the path.
4. **Route.** `router_handle()` looks the method and the path up in its route table. `GET` and `HEAD` of any path go to the static files handler. Other methods get `405 Method Not Allowed`, and unknown ones `501 Not Implemented`.
5. **Resolve the path.** The leading `/` is removed and the path is joined to the document root, `DOCUMENT_ROOT` in `config.h`. Its default, `.`, is the folder the server was started in. For example, `/pages/status.html` becomes `./pages/status.html`.
6. **Respond.** The handler, `static_files_handle()`, opens the file once and fills an `HttpResponse` struct with the status, the headers and the open file as its body. If the file can't be opened, or is a directory, it fills a 404 response instead. The handler never touches the socket: `connection_handle()` sends the status line and headers, then the file body in 4 KB chunks (no body for `HEAD`), and closes the file.
7. **Log and close.** `connection_handle()` logs one line with the method, the path and the status. Then `main.c` closes the connection (`Connection: close`) and waits for the next client.

## HTTP protocol support

This section lists which parts of HTTP the server implements. ✅ means implemented, ⚠️ means partly implemented and ❌ means not implemented.

### Requests

| Feature | Status | Notes |
| --- | --- | --- |
| Request line | ✅ | The method and the path are taken from the first line. |
| Methods | ⚠️ | `GET` and `HEAD` are served. `POST`, `PUT`, `DELETE`, `PATCH` and `OPTIONS` are recognized but get `405 Method Not Allowed` with `Allow: GET, HEAD`. Unknown methods get `501 Not Implemented`. A route table in `src/server/router.c` decides. |
| HTTP version | ❌ | The version in the request line is ignored. |
| Request headers | ❌ | They are read from the socket but not parsed. |
| Request body | ❌ | Ignored. |
| Query strings | ❌ | `/index.html?v=1` is treated as a file literally named `index.html?v=1`, so it returns 404. |
| Percent-encoding | ❌ | Sequences such as `%20` are not decoded. |
| Request size | ⚠️ | Only one `recv()` call is made, so only the first 4 KB (`REQUEST_MAX_BYTES`) of a request is read. |

### Responses

| Feature | Status | Notes |
| --- | --- | --- |
| Status line | ✅ | Always `HTTP/1.1`. |
| Status codes | ⚠️ | `200 OK`, `404 Not Found`, `405 Method Not Allowed` and `501 Not Implemented` are sent. `201`, `400`, `401`, `403` and `500` are defined in the `HttpStatus` enum but not used yet. A malformed request line gets 501 instead of 400. |
| `Content-Type` | ✅ | Chosen from the file extension. See [MIME types](#mime-types). |
| `Content-Length` | ✅ | The size of the file in bytes. |
| `Connection: close` | ✅ | One request per connection. Keep-alive is not supported. |
| `Server` | ✅ | `AWetServerV1.0`, defined in `include/config.h`. |
| Custom headers | ✅ | Up to 20 per response with `http_response_add_header()`. Every `200` response includes a demo header, `Server-Token: 987654321`. |
| `HEAD` without a body | ✅ | The same head as `GET`, `Content-Length` included, and no body. |
| `Allow` | ✅ | Sent with every `405` response. |
| Chunked transfer encoding | ❌ | The file is sent in 4 KB pieces, but as a normal body with `Content-Length`, not with `Transfer-Encoding: chunked`. |
| `Date`, caching (`ETag`, `Last-Modified`), `Range`, compression | ❌ | Not implemented. |
| Default file for `/` | ❌ | `GET /` returns 404. There is no automatic `index.html` and no directory listing. |
| HTTPS | ❌ | Plain HTTP only. |

### MIME types

| Extension | `Content-Type` |
| --- | --- |
| `.html`, `.htm` | `text/html; charset=UTF-8` |
| `.css` | `text/css; charset=UTF-8` |
| `.json` | `application/json` |
| `.png` | `image/png` |
| Any other extension, or no extension | `text/plain; charset=UTF-8` |

Everything about MIME types lives in [src/http/mime.c](src/http/mime.c). To support a new extension, add a row to the `EXTENSIONS` table. If the type itself is new, also add a value to the `MimeType` enum in [include/http/mime.h](include/http/mime.h) and its string to `mime_type_string()`. The compiler warns you if you forget the string.

### Example responses

A file that exists:

```text
$ curl -i http://localhost:8080/index.html
HTTP/1.1 200 OK
Content-Type: text/html; charset=UTF-8
Content-Length: 777
Connection: close
Server: AWetServerV1.0
Server-Token: 987654321

<!DOCTYPE html>
...
```

A file that doesn't exist:

```text
$ curl -i http://localhost:8080/missing.html
HTTP/1.1 404 Not Found
Content-Type: application/json
Content-Length: 32
Connection: close
Server: AWetServerV1.0

{"Error 404": "File Not found."}
```

A method without a route:

```text
$ curl -i -X POST http://localhost:8080/index.html
HTTP/1.1 405 Method Not Allowed
Content-Type: application/json
Content-Length: 36
Connection: close
Server: AWetServerV1.0
Allow: GET, HEAD

{"Error 405": "Method Not Allowed."}
```

## Project structure

The code is split into layers. Each layer only uses the layers below it:

```text
main.c, signals.c      the program: start, accept loop, Ctrl+C
server/                  and each client: connection.c receives and sends, router.c picks a handler
      │
handlers/              decide the answer: static_files.c fills a response with a file or a 404
      │
http/                  the HTTP protocol: parse requests, describe responses (no I/O)
      │
net/                   TCP sockets: open, accept, receive, send

util/log.c             writes the log; used by the program and the handlers, never by http/ or net/
config.h               the settings; only the program reads them, and passes them down
```

`http/` and `net/` never print: when something fails they return an error, and `errno` says why. The caller decides what to log. Settings travel the same way: only the program reads `config.h`, and the other layers get what they need, such as the port, the server name or the document root, as function parameters.

```text
nano-server-c/
├── src/
│   ├── main.c                # Entry point: open the socket, accept loop, shut down
│   ├── signals.c             # Ctrl+C and SIGTERM request a clean stop, SIGPIPE is ignored
│   ├── net/
│   │   ├── tcp_server.c      # socket(), bind(), listen(), accept(), close()
│   │   └── socket_io.c       # Receive text, send every byte of a buffer
│   ├── http/
│   │   ├── method.c          # "GET" ⇄ HTTP_METHOD_GET
│   │   ├── status.c          # 404 → "Not Found"
│   │   ├── mime.c            # ".css" → "text/css; charset=UTF-8"
│   │   ├── request.c         # Parses the request line (no I/O)
│   │   └── response.c        # Describes a response and writes its head (no I/O)
│   ├── handlers/             # One handler per kind of answer; their signature is in handler.h
│   │   └── static_files.c    # Fills a response: 200 and the file, or 404
│   ├── server/
│   │   ├── connection.c      # One client: receive, parse, send the response, log one line
│   │   └── router.c          # Route table: method + path → handler, or 405 / 501
│   └── util/
│       └── log.c             # The only code that writes to the console: time, level, message
├── include/                  # One header per module, same folders as src/, plus config.h
├── tests/                    # make test: one program per module
│   ├── test.h                # CHECK(), CHECK_INT(), CHECK_STR() and the summary line
│   ├── test_*.c              # test_request.c tests src/http/request.c, and so on
│   └── fixtures/site/        # A small site that the handler tests serve
├── bin/                      # The compiled server and the demo site it serves
│   ├── index.html            # Home page: overview and architecture diagrams
│   ├── pages/                # One page per HTTP feature
│   ├── styles.css            # The one stylesheet for every page
│   ├── assets/site.js        # Shared script: navigation, diagrams, demo helpers
│   ├── vendor/               # Mermaid 11.17.2 (MIT), which draws the diagrams
│   ├── image_0001.png        # 2 MB image for the streaming demo
│   └── samples/              # info.json, chip.png and notes.txt, to test other MIME types
├── build/                    # Object files, dependency files and test programs (generated, ignored by git)
├── DESIGN.md                 # Design decisions for the demo site
├── Makefile
└── compile_flags.txt         # Include path for clangd and other editor tools
```

## Configuration

The server has no command-line options. All settings are constants in [include/config.h](include/config.h). After you change one, run `make`: it recompiles every source file that includes that header. Only `main.c` and `server/` include it: they pass the values to the other modules as function parameters.

| Setting | Constant | Default |
| --- | --- | --- |
| Port | `SERVER_PORT` | `8080` |
| Pending connection queue | `LISTEN_BACKLOG` | `3` |
| Seconds a client can stay silent before it is dropped | `CLIENT_TIMEOUT_SECONDS` | `5` |
| Folder the files are served from | `DOCUMENT_ROOT` | `.`, the folder the server is started in |
| `Server` header value | `SERVER_NAME` | `AWetServerV1.0` |
| Longest request that is read | `REQUEST_MAX_BYTES` | `4096` bytes |
| Buffer for the response head | `RESPONSE_HEAD_MAX` | `4096` bytes |
| Size of each file chunk | `FILE_CHUNK_SIZE` | `4096` bytes |

The server checks `DOCUMENT_ROOT` when it starts. If it isn't a folder, the server exits with a message such as `Can't serve files from missing: No such file or directory`.

Two limits belong to the HTTP code and live in its headers: `HTTP_PATH_MAX` (`4096`, the longest path, in [include/http/request.h](include/http/request.h)) and `HTTP_RESPONSE_MAX_HEADERS` (`20`, custom headers per response, in [include/http/response.h](include/http/response.h)). If you raise `REQUEST_MAX_BYTES`, raise `HTTP_PATH_MAX` with it: otherwise the build stops with an error message that says so.

## Limitations and known issues

Nano Server C is made for learning, not for production use.

- **Don't expose it to an untrusted network.** Paths with `..` or an absolute path (for example `GET //etc/passwd`) are blocked, but any other file under `DOCUMENT_ROOT` can be read, and the server has had no security review. It also listens on all network interfaces, so other devices on your network can reach it.
- **One client at a time.** The server is single-threaded and blocking. A slow client delays every other client. A client that sends nothing, or stops reading the response, is dropped after `CLIENT_TIMEOUT_SECONDS` (5 s), so it can't block the server forever. Several such clients in a row still add up, and a client that reads very slowly keeps the server busy until its download ends.

See [Known issues in Docs.md](Docs.md#12-known-issues) for the full list, with the location of each problem and how to fix it.
