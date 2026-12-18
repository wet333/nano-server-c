#ifndef CONFIG_H
#define CONFIG_H

// Server settings. Only the program layer reads this file: main.c and
// server/. The layers below it (handlers/, http/, net/) get these values as
// function parameters, so they don't depend on it. Run `make` again after
// changing a value.
//
// Two limits belong to http/ and live in its headers instead, next to the
// structs they size: HTTP_PATH_MAX in http/request.h and
// HTTP_RESPONSE_MAX_HEADERS in http/response.h.

// --- Network ---

// TCP port the server listens on
#define SERVER_PORT 8080

// Connections the kernel keeps waiting while the server is busy with a client
#define LISTEN_BACKLOG 3

// Seconds a client can go without sending or reading anything before the
// server drops it and moves on to the next one
#define CLIENT_TIMEOUT_SECONDS 5

// --- Content ---

// Folder the files are served from. A relative path is relative to the folder
// the server is started in, so "." serves that folder.
#define DOCUMENT_ROOT "."

// Value of the "Server" response header
#define SERVER_NAME "AWetServerV1.0"

// --- Buffers ---
// Each one is on the stack while connection.c serves a client. One value per
// job, so changing one doesn't change the others.

// Longest request the server reads, in bytes. It makes a single recv(), so
// the request line must arrive within these bytes.
#define REQUEST_MAX_BYTES 4096

// Room for the response head: the status line and every header
#define RESPONSE_HEAD_MAX 4096

// A file is read and sent in chunks of this size, so memory use doesn't
// depend on the file size
#define FILE_CHUNK_SIZE 4096

#endif
