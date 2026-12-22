#pragma once

// Server settings. Only main.c and server/ read this file: the layers below
// get these values as parameters. Run `make` again after changing one.

#define SERVER_PORT 8080

// Connections the kernel keeps waiting while the server is busy with a client
#define LISTEN_BACKLOG 3

// Seconds without progress before a client is dropped
#define CLIENT_TIMEOUT_SECONDS 5

// Folder the files are served from, relative to where the server is started
#define DOCUMENT_ROOT "."

// Value of the "Server" response header
#define SERVER_NAME "AWetServerV1.0"

// Buffers, in bytes: the longest request that is read, the response head
// (status line and headers), and each piece of a file that is sent
#define REQUEST_MAX_BYTES 4096
#define RESPONSE_HEAD_MAX 4096
#define FILE_CHUNK_SIZE 4096
