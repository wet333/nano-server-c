# Nano Server C

A small web server, written from scratch in C.

- It serves static files over HTTP/1.1.
- It uses only the C standard library and POSIX sockets. It has no other dependencies.
- It is under 1,200 lines of C, comments included.
- It is a learning project. Do not use it in production.

## Contents

1. [What it is](#what-it-is)
2. [Quick start](#quick-start)
3. [The demo site](#the-demo-site)
4. [The log](#the-log)
5. [Tests](#tests)
6. [How it works](#how-it-works)
7. [HTTP support](#http-support)
8. [Configuration](#configuration)
9. [Limitations](#limitations)
10. [Words used in this README](#words-used-in-this-readme)

## What it is

Nano Server C shows what a web server does under the hood.

It does four things:

1. It opens a TCP socket.
2. It reads raw bytes from a client.
3. It reads the first line of the HTTP request.
4. It writes an HTTP response back.

The code is split into small modules. Each module has one job.

Do you want the details? Read the [technical documentation](Docs.md). It has diagrams.

### Features

- **Static files.** It serves files from one folder. By default, this is the folder you start the server in.
- **Request line.** It reads the method and the path from the first line of the request.
- **Responses.** It sends HTTP/1.1 responses with these headers: `Content-Type`, `Content-Length`, `Connection` and `Server`.
- **File types.** It picks the `Content-Type` from the file extension. It knows HTML, CSS, JSON, PNG and plain text.
- **Large files.** It sends files in 4 KB blocks. A large file is never loaded fully into memory.
- **Missing files.** It answers `404 Not Found`, with a JSON body.
- **Tests.** `make test` runs one test program per module. It needs no test library.

## Quick start

You need:

- Linux or macOS
- `gcc`
- `make`

### Start the server

**Step 1.** Compile the server. This creates `bin/server`.

```bash
make
```

**Step 2.** Go to the `bin` folder.

```bash
cd bin
```

**Step 3.** Start the server. It listens on port 8080.

```bash
./server
```

### Open a page

Open this address in your browser: <http://localhost:8080/index.html>

Or use curl:

```bash
curl -i http://localhost:8080/index.html
```

### Stop the server

Press `Ctrl+C`.

The server closes its socket before it exits. You can start it again right away.

### Clean up

```bash
make clean
```

This deletes the `build/` folder and `bin/server`. The demo site in `bin/` stays.

## The demo site

The `bin/` folder holds a one-page demo. Open <http://localhost:8080/index.html> and press a request. The page sends a real request to the server and shows the real answer: the status, one line on why the server answered that way, the headers and the body.

The answer fills a field of color: coral when the server sends the file, red when it refuses. Under the status, one square stands for each 4 KB piece the server sends, and the squares fill as the bytes arrive. On a wide screen the answer has a column of its own, and the page opens on the answer for itself, `GET /index.html`. On a phone it opens under the request you pressed.

The requests come in two groups: what the server sends and what it refuses.

| Button | What it shows |
| --- | --- |
| `GET /index.html` | This page, sent as `text/html` |
| `GET /samples/info.json` | A JSON file, sent as `application/json` |
| `GET /samples/chip.png` | A PNG image |
| `GET /samples/notes.txt` | A type the server doesn't know, sent as `text/plain` |
| `GET /samples/garden.png` | A 2 MB image, sent in 4 KB chunks: 492 squares |
| `HEAD /samples/garden.png` | The headers only: 492 empty squares, because there is no body |
| `GET /missing.html` | 404 for a file that doesn't exist |
| `GET //etc/passwd` | 404 for a path outside the folder: the server blocks it |
| `POST /index.html` | 405, with the `Allow` header |
| `BREW /index.html` | 501 for a method the server doesn't know |

You can also send your own method and path. The whole demo is two files, `index.html` and `styles.css`, with no library and no downloaded fonts. Start the server from `bin/`, because the demo asks for its files by their full path. The design and its decisions are in [DESIGN.md](DESIGN.md).

## The log

The server writes its log to the console.

- **At startup,** it logs the folder it serves.
- **For each request,** it logs one line: the method, the path and the answer.
- **For a 404,** it also logs why the file could not be opened.
- **For a server error,** it writes to stderr, with the level `ERROR`.

Example:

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

Each line is written at once. So `./server > server.log` and `./server | tee server.log` show it right away.

## Tests

Run all the tests:

```bash
make test
```

### What `make test` does

1. It builds one test program per module, from the `tests/` folder.
2. It runs each program from the project root.

There is no test library. [tests/test.h](tests/test.h) has three small macros.

### When every check passes

Each program prints one line:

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

### When a check fails

The program prints:

- the file and the line of the check,
- the value it got,
- the value it expected.

Then `make test` exits with an error.

### What the tests cover

- the request parser
- the methods
- the status codes
- the MIME types
- the response head
- the log
- the file handler, on a small site in `tests/fixtures/site`
- the router
- whole requests through `connection.c`. They use a `socketpair()`, so they open no port.

To see what each program checks, read [the tests in Docs.md](Docs.md#with-the-tests).

## How it works

The diagram shows the path of one request, from top to bottom. Each box names the step and the file that does it. The numbers match the steps in the list below.

```mermaid
flowchart TD
    start["<b>1. Start</b><br/>main.c<br/>opens port 8080"]
    accept["<b>2. Accept</b><br/>main.c<br/>waits for a client"]
    read["<b>3. Read and parse</b><br/>connection.c<br/>reads the request"]
    route["<b>4. Route</b><br/>router.c<br/>checks the method"]
    find["<b>5. Find the file</b><br/>static_files.c<br/>joins the path to the root"]
    build["<b>6. Build the response</b><br/>static_files.c<br/>200 or 404"]
    refuse["<b>Refuse</b><br/>router.c<br/>405 or 501"]
    send["<b>7. Send</b><br/>connection.c<br/>sends the response"]
    done["<b>8. Log and close</b><br/>connection.c logs<br/>main.c closes"]

    start --> accept --> read --> route
    route -->|GET or HEAD| find --> build --> send
    route -->|other methods| refuse --> send
    send --> done
    done -->|next client| accept
```

One request goes through eight steps:

1. **Start.** `main()` checks that the document root is a folder. Then `tcp_server_open()` creates an IPv4 TCP socket. It binds the socket to port 8080, on all network interfaces, and starts to listen.
2. **Accept.** The main loop in `main.c` waits in `tcp_server_accept()`. It handles one client at a time.
3. **Read and parse.** `connection_handle()` reads up to 4 KB from the socket. Then `http_request_parse()` reads the first line of the request. It puts the method and the path in an `HttpRequest` struct.
4. **Route.** `router_handle()` looks up the method and the path in its route table.
   - `GET` and `HEAD` go to the static files handler, for any path.
   - Other known methods get `405 Method Not Allowed`.
   - Unknown methods get `501 Not Implemented`.
5. **Find the file.** The server removes the first `/` of the path. Then it joins the path to the document root. For example, `/samples/info.json` becomes `./samples/info.json`.
6. **Build the response.** The handler, `static_files_handle()`, opens the file once. It fills an `HttpResponse` struct with the status, the headers and the open file.
   - If the file can't be opened, or is a folder, the handler fills a 404 response instead.
   - The handler never touches the socket.
7. **Send.** `connection_handle()` sends the status line and the headers. Then it sends the file in 4 KB chunks, and closes the file. For `HEAD`, it sends no body.
8. **Log and close.** `connection_handle()` logs one line: the method, the path and the status. Then `main.c` closes the connection (`Connection: close`), and waits for the next client.

## HTTP support

This section lists the parts of HTTP that the server implements.

How to read the tables:

- ✅ **Yes**: implemented.
- ⚠️ **Partly**: partly implemented.
- ❌ **No**: not implemented.

### Requests

| Feature | Support | Notes |
| --- | --- | --- |
| Request line | ✅ Yes | The server reads the method and the path from the first line. |
| Methods | ⚠️ Partly | Only `GET` and `HEAD` are served. See [Methods](#methods). |
| HTTP version | ❌ No | The server ignores the version in the request line. |
| Request headers | ❌ No | The server reads them, but does not parse them. |
| Request body | ❌ No | The server ignores it. |
| Query strings | ❌ No | `/index.html?v=1` is read as a file named `index.html?v=1`. So the answer is 404. |
| Percent-encoding | ❌ No | The server does not decode `%20` and similar codes. |
| Request size | ⚠️ Partly | The server reads only the first 4 KB of a request (`REQUEST_MAX_BYTES`). It calls `recv()` only once. |

#### Methods

| Method | Answer |
| --- | --- |
| `GET`, `HEAD` | Served |
| `POST`, `PUT`, `DELETE`, `PATCH`, `OPTIONS` | `405 Method Not Allowed`, with `Allow: GET, HEAD` |
| Any other method | `501 Not Implemented` |

The route table in `src/server/router.c` decides.

### Responses

| Feature | Support | Notes |
| --- | --- | --- |
| Status line | ✅ Yes | Always `HTTP/1.1`. |
| Status codes | ⚠️ Partly | See [Status codes](#status-codes). |
| `Content-Type` | ✅ Yes | Picked from the file extension. See [MIME types](#mime-types). |
| `Content-Length` | ✅ Yes | The size of the file, in bytes. |
| `Connection: close` | ✅ Yes | One request per connection. No keep-alive. |
| `Server` | ✅ Yes | `AWetServerV1.0`. Set in `include/config.h`. |
| Custom headers | ✅ Yes | Up to 20 per response, with `http_response_add_header()`. |
| `HEAD` without a body | ✅ Yes | The same head as `GET`, with `Content-Length`. No body. |
| `Allow` | ✅ Yes | Sent with every `405` response. |
| Chunked transfer encoding | ❌ No | See the note below. |
| `Date` | ❌ No | |
| Caching: `ETag`, `Last-Modified` | ❌ No | |
| `Range` | ❌ No | |
| Compression | ❌ No | |
| Default file for `/` | ❌ No | `GET /` answers 404. There is no automatic `index.html`, and no folder listing. |
| HTTPS | ❌ No | Plain HTTP only. |

Two notes:

- **Demo header.** Every `200` response has a demo header: `Server-Token: 987654321`.
- **Chunks.** The server sends the file in 4 KB pieces. But it sends them as a normal body, with `Content-Length`. It does not use `Transfer-Encoding: chunked`.

#### Status codes

| Code | Sent by the server? |
| --- | --- |
| `200 OK` | ✅ Yes |
| `404 Not Found` | ✅ Yes |
| `405 Method Not Allowed` | ✅ Yes |
| `501 Not Implemented` | ✅ Yes |
| `201`, `400`, `401`, `403`, `500` | ❌ Not yet. They are defined in the `HttpStatus` enum. |

A malformed request line gets `501`, not `400`.

### MIME types

The MIME type tells the browser what kind of file it gets.

| Extension | `Content-Type` |
| --- | --- |
| `.html`, `.htm` | `text/html; charset=UTF-8` |
| `.css` | `text/css; charset=UTF-8` |
| `.json` | `application/json` |
| `.png` | `image/png` |
| Any other extension, or no extension | `text/plain; charset=UTF-8` |

All the MIME code is in [src/http/mime.c](src/http/mime.c).

#### Add a new extension

1. Open [src/http/mime.c](src/http/mime.c).
2. Add a row to the `EXTENSIONS` table.

Is the MIME type itself new? Then also do these steps:

3. Add a value to the `MimeType` enum, in [include/http/mime.h](include/http/mime.h).
4. Add its string to `mime_type_string()`.

If you forget step 4, the compiler warns you.

### Example responses

#### The file exists: 200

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

#### The file does not exist: 404

```text
$ curl -i http://localhost:8080/missing.html
HTTP/1.1 404 Not Found
Content-Type: application/json
Content-Length: 32
Connection: close
Server: AWetServerV1.0

{"Error 404": "File Not found."}
```

#### The method has no route: 405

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

## Configuration

The server has no command-line options. All the settings are constants in [include/config.h](include/config.h).

### Change a setting

1. Edit the constant in [include/config.h](include/config.h).
2. Run `make`. It recompiles every file that includes `config.h`.

Only `main.c` and the files in `server/` include `config.h`. They pass the values to the other modules as function parameters.

### Settings

| Setting | Constant | Default |
| --- | --- | --- |
| Port | `SERVER_PORT` | `8080` |
| Queue of waiting connections | `LISTEN_BACKLOG` | `3` |
| Seconds before a silent client is dropped | `CLIENT_TIMEOUT_SECONDS` | `5` |
| Folder the files are served from | `DOCUMENT_ROOT` | `.` (the folder the server is started in) |
| Value of the `Server` header | `SERVER_NAME` | `AWetServerV1.0` |
| Longest request that is read | `REQUEST_MAX_BYTES` | `4096` bytes |
| Buffer for the response head | `RESPONSE_HEAD_MAX` | `4096` bytes |
| Size of each file chunk | `FILE_CHUNK_SIZE` | `4096` bytes |

The server checks `DOCUMENT_ROOT` when it starts. If it is not a folder, the server stops with a message like this one:

```text
Can't serve files from missing: No such file or directory
```

### Limits in the HTTP code

Two limits belong to the HTTP code. They are in its headers, not in `config.h`.

| Constant | Value | Meaning | File |
| --- | --- | --- | --- |
| `HTTP_PATH_MAX` | `4096` | The longest path | [include/http/request.h](include/http/request.h) |
| `HTTP_RESPONSE_MAX_HEADERS` | `20` | Custom headers per response | [include/http/response.h](include/http/response.h) |

> [!IMPORTANT]
> Do you raise `REQUEST_MAX_BYTES`? Then raise `HTTP_PATH_MAX` too. If you forget, the build stops, and the error message tells you.

## Limitations

Nano Server C is made for learning. It is not made for production.

### Security

> [!WARNING]
> **Do not expose the server to an untrusted network.**
>
> - It blocks paths with `..` and absolute paths, such as `GET //etc/passwd`.
> - But a client can read any other file under `DOCUMENT_ROOT`.
> - The server has had no security review.
> - It listens on all network interfaces. Other devices on your network can reach it.

### One client at a time

- The server is single-threaded and blocking. A slow client delays every other client.
- A client that sends nothing is dropped after 5 seconds (`CLIENT_TIMEOUT_SECONDS`). A client that stops reading the response is dropped too. So one client can't block the server forever.
- But several such clients in a row still add up.
- A client that reads very slowly keeps the server busy until its download ends.

### More issues

For the full list, read [Known issues in Docs.md](Docs.md#12-known-issues). It tells where each problem is, and how to fix it.

## Words used in this README

| Word | Meaning |
| --- | --- |
| **TCP** | The protocol that carries bytes between two computers, in order and without loss. |
| **Socket** | One end of a network connection. A program reads and writes bytes through it. |
| **Request line** | The first line of an HTTP request. For example: `GET /index.html HTTP/1.1`. |
| **Method** | The verb of a request, such as `GET` or `POST`. |
| **Status code** | The number in the first line of a response, such as `200` or `404`. |
| **Header** | A `Name: value` line after the first line of a request or a response. |
| **MIME type** | A label for the kind of file, such as `text/html`. The browser uses it. |
| **Document root** | The folder the server serves files from. |
| **Handler** | The code that decides the answer to a request. |
| **Route table** | A list that links each method and path to a handler. |
