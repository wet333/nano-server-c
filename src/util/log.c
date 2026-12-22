#include "util/log.h"

#include <stdarg.h>
#include <time.h>

void log_line(FILE *stream, const char *level, const char *format, ...) {
    char clock[] = "??:??:??";
    time_t now = time(NULL);
    struct tm local;
    if (localtime_r(&now, &local) != NULL) {
        strftime(clock, sizeof(clock), "%H:%M:%S", &local);
    }
    fprintf(stream, "%s %-5s ", clock, level);

    va_list args;
    va_start(args, format);
    vfprintf(stream, format, args);
    va_end(args);

    fputc('\n', stream);
    fflush(stream); // otherwise, lines written to a pipe or a file show up late
}
