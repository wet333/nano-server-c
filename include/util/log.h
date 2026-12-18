#ifndef UTIL_LOG_H
#define UTIL_LOG_H

// The only module that writes to the console. Every message becomes one line
// with the time and a level:
//
//     14:03:27 INFO  GET /index.html -> 200 OK
//     14:03:31 ERROR Can't send the response: Broken pipe
//
// Each line is written at once, also when the output goes to a pipe or a file.
//
// Only main.c, server/ and handlers/ log. net/ and http/ never do: they
// return an error code (and errno says why), and the caller decides what to
// say. That keeps them free of side effects and easy to test.
//
// `format` is a printf format without the final '\n'. For the text of errno,
// pass strerror(errno) as an argument.

// Normal events, written to stdout.
__attribute__((format(printf, 1, 2)))
void log_info(const char *format, ...);

// Something failed on the server's side, written to stderr.
__attribute__((format(printf, 1, 2)))
void log_error(const char *format, ...);

#endif
