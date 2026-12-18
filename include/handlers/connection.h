#ifndef HANDLERS_CONNECTION_H
#define HANDLERS_CONNECTION_H

// Serves one client: receives its request, parses and logs it, and sends the
// response. Doesn't close `client_fd`: the code that accepted it does.
void connection_handle(int client_fd);

#endif
