#pragma once

#include <stdio.h>

// The only module that writes to the console, one line per message:
//
//     14:03:27 INFO  GET /index.html -> 200 OK
//
// Only main.c, server/ and handlers/ log. net/ and http/ return errors, and
// the caller decides what to say.

// Normal events go to stdout, failures on the server's side to stderr. Both
// take a printf format without the final '\n'.
#define log_info(...)  log_line(stdout, "INFO", __VA_ARGS__)
#define log_error(...) log_line(stderr, "ERROR", __VA_ARGS__)

__attribute__((format(printf, 3, 4)))
void log_line(FILE *stream, const char *level, const char *format, ...);
