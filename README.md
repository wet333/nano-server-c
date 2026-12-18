# Nano Server C

A minimal HTTP/1.1 static file server written from scratch in C, using only the C standard library and POSIX sockets.

Nano Server C is a learning project. It shows what a web server does under the hood: it opens a TCP socket, reads raw bytes from a client, parses the HTTP request line and writes a well-formed HTTP response back. The whole server is under 800 lines of C, comments included, split into small modules with one job each, and it has no external dependencies.

For a walkthrough of the internals, with diagrams, see the [technical documentation](Docs.md).

## Features

- Serves static files from the directory it is started in.
- Parses the HTTP request line to get the method and the requested path.
- Builds HTTP/1.1 responses with a status line and the `Content-Type`, `Content-Length`, `Connection` and `Server` headers.
- Picks the `Content-Type` from the file extension (HTML, CSS, JSON, PNG and plain text).
- Sends files in 4 KB blocks, so a large file is never loaded fully into memory.
- Returns `404 Not Found` with a JSON body when the requested file doesn't exist.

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

Each request is logged to the console:

```text
Server initialized on port 8080

Listening for connections...
Request Method: GET
Request Path: index.html
Reading file: index.html
File index.html sent.
Listening for connections...
```

`make clean` deletes the `build/` directory and `bin/server`. The demo site in `bin/` stays.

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

1. **Startup.** `tcp_server_open()` creates an IPv4 TCP socket, binds it to port 8080 on all network interfaces and starts listening.
2. **Accept.** The main loop in `main.c` blocks on `tcp_server_accept()` and handles one client at a time.
3. **Read and parse.** `connection_handle()` reads up to 4 KB from the socket, and `http_request_parse()` turns the first line of the request into an `HttpRequest` struct with the method and the path.
4. **Resolve the path.** The leading `/` is removed and the path is opened relative to the server's working directory. For example, `/pages/status.html` becomes `./pages/status.html`.
5. **Respond.** `static_files_serve()` opens the file once, fills an `HttpResponse` struct, and `http_response_send()` sends the status line and headers. Then the file body follows in 4 KB chunks. If the file can't be opened, the server sends a 404 response instead.
6. **Close.** `main.c` closes the connection (`Connection: close`) and waits for the next client.

## HTTP protocol support

This section lists which parts of HTTP the server implements. ✅ means implemented, ⚠️ means partly implemented and ❌ means not implemented.

### Requests

| Feature | Status | Notes |
| --- | --- | --- |
| Request line | ✅ | The method and the path are taken from the first line. |
| Methods | ⚠️ | `GET`, `POST`, `PUT`, `DELETE`, `PATCH`, `HEAD` and `OPTIONS` are recognized and logged, but every request is answered as a `GET`. Unknown methods are also answered. |
| HTTP version | ❌ | The version in the request line is ignored. |
| Request headers | ❌ | They are read from the socket but not parsed. |
| Request body | ❌ | Ignored. |
| Query strings | ❌ | `/index.html?v=1` is treated as a file literally named `index.html?v=1`, so it returns 404. |
| Percent-encoding | ❌ | Sequences such as `%20` are not decoded. |
| Request size | ⚠️ | Only one `recv()` call is made, so only the first 4 KB of a request is read. |

### Responses

| Feature | Status | Notes |
| --- | --- | --- |
| Status line | ✅ | Always `HTTP/1.1`. |
| Status codes | ⚠️ | Only `200 OK` and `404 Not Found` are sent. `201`, `400`, `401`, `403` and `500` are defined in the `HttpStatus` enum but not used yet. |
| `Content-Type` | ✅ | Chosen from the file extension. See [MIME types](#mime-types). |
| `Content-Length` | ✅ | The size of the file in bytes. |
| `Connection: close` | ✅ | One request per connection. Keep-alive is not supported. |
| `Server` | ✅ | `AWetServerV1.0`, defined in `include/config.h`. |
| Custom headers | ✅ | Up to 20 per response with `http_response_add_header()`. Every `200` response includes a demo header, `Server-Token: 987654321`. |
| `HEAD` without a body | ❌ | `HEAD` responses include the full body. |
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

## Project structure

The code is split into layers. Each layer only uses the layers below it:

```text
main.c, signals.c      the program: start, accept loop, Ctrl+C
      │
handlers/              what the server does with a request
      │
http/                  the HTTP protocol: parse requests, build responses
      │
net/                   TCP sockets: open, accept, receive, send
```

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
│   │   └── response.c        # Builds, serializes and sends a response
│   └── handlers/
│       ├── connection.c      # One client: receive, parse, log, respond
│       └── static_files.c    # A file from disk: 200 and its bytes, or 404
├── include/                  # One header per module, same folders as src/, plus config.h
├── bin/                      # The compiled server and the demo site it serves
│   ├── index.html            # Home page: overview and architecture diagrams
│   ├── pages/                # One page per HTTP feature
│   ├── styles.css            # The one stylesheet for every page
│   ├── assets/site.js        # Shared script: navigation, diagrams, demo helpers
│   ├── vendor/               # Mermaid 11.17.2 (MIT), which draws the diagrams
│   ├── image_0001.png        # 2 MB image for the streaming demo
│   └── samples/              # info.json, chip.png and notes.txt, to test other MIME types
├── build/                    # Object files and dependency files (generated, ignored by git)
├── DESIGN.md                 # Design decisions for the demo site
├── Makefile
└── compile_flags.txt         # Include path for clangd and other editor tools
```

## Configuration

The server has no command-line options. All settings are constants in [include/config.h](include/config.h). After you change one, run `make`: it recompiles every source file that includes that header.

| Setting | Constant | Default |
| --- | --- | --- |
| Port | `SERVER_PORT` | `8080` |
| Pending connection queue | `LISTEN_BACKLOG` | `3` |
| Seconds a client can stay silent before it is dropped | `CLIENT_TIMEOUT_SECONDS` | `5` |
| Buffer size for requests, response heads and file chunks | `BUFFER_SIZE` | `4096` bytes |
| `Server` header value | `SERVER_NAME` | `AWetServerV1.0` |
| Custom headers per response | `RESPONSE_MAX_HEADERS` | `20` |

## Limitations and known issues

Nano Server C is made for learning, not for production use.

- **Don't expose it to an untrusted network.** Request paths are not checked, so a client can use `..` segments or an absolute path (for example `GET //etc/passwd`) to read any file that the server process can read. The server also listens on all network interfaces, so other devices on your network can reach it.
- **One client at a time.** The server is single-threaded and blocking. A slow client delays every other client. A client that sends nothing, or stops reading the response, is dropped after `CLIENT_TIMEOUT_SECONDS` (5 s), so it can't block the server forever. Several such clients in a row still add up, and a client that reads very slowly keeps the server busy until its download ends.
- **Directories.** A request for a directory, such as `/pages`, returns `200` with an invalid `Content-Length` and an empty body.

See [Known issues in Docs.md](Docs.md#12-known-issues) for the full list, with the location of each problem and how to fix it.
