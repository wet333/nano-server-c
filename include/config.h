#ifndef CONFIG_H
#define CONFIG_H

// Server settings. Every value that can be tuned lives here, so the rest of
// the code has no magic numbers. Run `make` again after changing one.

// TCP port the server listens on
#define SERVER_PORT 8080

// Connections the kernel keeps waiting while the server is busy with a client
#define LISTEN_BACKLOG 3

// Seconds a client can go without sending or reading anything before the
// server drops it and moves on to the next one
#define CLIENT_TIMEOUT_SECONDS 5

// Size of the request buffer, of the response head and of each file chunk
#define BUFFER_SIZE 4096

// Value of the "Server" response header
#define SERVER_NAME "AWetServerV1.0"

// Custom headers that one response can hold
#define RESPONSE_MAX_HEADERS 20

#endif
