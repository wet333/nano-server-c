#include "signals.h"

#include <signal.h>
#include <stddef.h>

// Set by the signal handler. volatile sig_atomic_t is the only type that a
// handler can write safely.
static volatile sig_atomic_t stop_requested = 0;

static void on_stop_signal(int signal_number) {
    (void)signal_number;
    stop_requested = 1;
}

void signals_setup(void) {
    // No SA_RESTART: the signal must interrupt a blocked accept(), so the main
    // loop wakes up and sees the stop request
    struct sigaction stop_action = {0};
    stop_action.sa_handler = on_stop_signal;
    sigemptyset(&stop_action.sa_mask);
    sigaction(SIGINT, &stop_action, NULL);
    sigaction(SIGTERM, &stop_action, NULL);

    // A client that disconnects mid-response makes send() fail with EPIPE
    // instead of killing the whole server
    signal(SIGPIPE, SIG_IGN);
}

bool signals_stop_requested(void) {
    return stop_requested != 0;
}
