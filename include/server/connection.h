#ifndef SERVER_CONNECTION_H
#define SERVER_CONNECTION_H

// Serves one client: receives its request, parses and logs it, asks the router
// for the response and sends it. The only module that reads from or writes to
// the client socket. Doesn't close `client_fd`: the code that accepted it does.
void connection_handle(int client_fd);

#endif
