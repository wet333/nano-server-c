#include "util/log.h"

#include <stdarg.h>
#include <stdio.h>
#include <time.h>

// Writes "HH:MM:SS LEVEL message\n" to `stream`
static void write_line(FILE *stream, const char *level, const char *format, va_list args) {
    char clock[sizeof("HH:MM:SS")] = "??:??:??";
    time_t now = time(NULL);
    struct tm local;
    if (localtime_r(&now, &local) != NULL) {
        strftime(clock, sizeof(clock), "%H:%M:%S", &local);
    }

    fprintf(stream, "%s %-5s ", clock, level);
    vfprintf(stream, format, args);
    fputc('\n', stream);

    // When stdout is a pipe or a file, the C library keeps what is written in
    // a buffer until it holds 4 KB, so lines would show up late and out of
    // order with stderr. Flushing after each line sends it at once.
    fflush(stream);
}

void log_info(const char *format, ...) {
    va_list args;
    va_start(args, format);
    write_line(stdout, "INFO", format, args);
    va_end(args);
}

void log_error(const char *format, ...) {
    va_list args;
    va_start(args, format);
    write_line(stderr, "ERROR", format, args);
    va_end(args);
}
