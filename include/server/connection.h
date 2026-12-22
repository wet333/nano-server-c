#pragma once

// Serves one client: receives its request, asks the router for the response,
// sends it and logs one line. Doesn't close `client_fd`.
void connection_handle(int client_fd);
