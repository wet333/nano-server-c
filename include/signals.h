#ifndef SIGNALS_H
#define SIGNALS_H

#include <stdbool.h>

// Makes SIGINT (Ctrl+C) and SIGTERM request a clean stop instead of killing
// the process, and ignores SIGPIPE so a client that disconnects can't kill it.
void signals_setup(void);

// True once SIGINT or SIGTERM was received.
bool signals_stop_requested(void);

#endif
