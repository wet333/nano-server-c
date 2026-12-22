// Tests for util/log.c: the line format, and which stream each level uses.
// Each test points stdout or stderr at a temporary file during one call.

#include <unistd.h>

#include "test.h"
#include "util/log.h"

static void info_call(void)  { log_info("GET /%s -> %d %s", "index.html", 200, "OK"); }
static void error_call(void) { log_error("Can't send the response: %s", "Broken pipe"); }

// Checks that `call` writes "HH:MM:SS" and then `expected` to `stream`, or
// nothing at all if `expected` is empty
static void check_log(void (*call)(void), FILE *stream, const char *expected) {
    FILE *file = tmpfile();
    CHECK(file != NULL);
    if (file == NULL) {
        return;
    }
    int saved_fd = dup(fileno(stream));
    dup2(fileno(file), fileno(stream));
    call();
    dup2(saved_fd, fileno(stream));
    close(saved_fd);

    char line[256] = "";
    rewind(file);
    size_t length = fread(line, 1, sizeof(line) - 1, file);
    fclose(file);

    int hours, minutes, seconds, clock_length = 0;
    sscanf(line, "%2d:%2d:%2d%n", &hours, &minutes, &seconds, &clock_length);
    CHECK_INT(clock_length, length > 0 ? 8 : 0);
    CHECK_STR(line + clock_length, expected);
}

int main(void) {
    check_log(info_call, stdout, " INFO  GET /index.html -> 200 OK\n"); // "INFO" padded to 5 characters
    check_log(info_call, stderr, "");
    check_log(error_call, stderr, " ERROR Can't send the response: Broken pipe\n");
    check_log(error_call, stdout, "");
    return TEST_REPORT();
}
