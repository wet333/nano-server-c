// Tests for util/log.c: the line format, and which stream each level uses.
// The log writes to stdout and stderr, so each test points that file
// descriptor at a temporary file for the duration of one call.

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "test.h"
#include "util/log.h"

typedef void (*LogCall)(void);

static void info_call(void)  { log_info("GET /%s -> %d %s", "index.html", 200, "OK"); }
static void error_call(void) { log_error("Can't send the response: %s", "Broken pipe"); }

// Runs `call` with `stream` (stdout or stderr) writing to a temporary file,
// and copies what it wrote into `text`
static void capture(FILE *stream, LogCall call, char *text, size_t size) {
    text[0] = '\0';
    FILE *file = tmpfile();
    if (file == NULL) {
        return;
    }

    int fd = fileno(stream);
    fflush(stream);
    int saved_fd = dup(fd);
    dup2(fileno(file), fd);

    call();

    fflush(stream);
    dup2(saved_fd, fd);
    close(saved_fd);

    rewind(file);
    size_t length = fread(text, 1, size - 1, file);
    text[length] = '\0';
    fclose(file);
}

// "HH:MM:SS", the clock at the start of every line
static int starts_with_clock(const char *line) {
    return strlen(line) >= 8
        && isdigit((unsigned char)line[0]) && isdigit((unsigned char)line[1]) && line[2] == ':'
        && isdigit((unsigned char)line[3]) && isdigit((unsigned char)line[4]) && line[5] == ':'
        && isdigit((unsigned char)line[6]) && isdigit((unsigned char)line[7]);
}

static void test_info(void) {
    char out[256] = ""; // all zeros: out + 8 stays readable if the line is short
    char err[256] = "";
    capture(stdout, info_call, out, sizeof(out));
    capture(stderr, info_call, err, sizeof(err));

    CHECK(starts_with_clock(out));
    CHECK_STR(out + 8, " INFO  GET /index.html -> 200 OK\n"); // "INFO" padded to 5 characters
    CHECK_STR(err, "");                                       // nothing on stderr
}

static void test_error(void) {
    char out[256] = "";
    char err[256] = ""; // all zeros: err + 8 stays readable if the line is short
    capture(stdout, error_call, out, sizeof(out));
    capture(stderr, error_call, err, sizeof(err));

    CHECK(starts_with_clock(err));
    CHECK_STR(err + 8, " ERROR Can't send the response: Broken pipe\n");
    CHECK_STR(out, ""); // nothing on stdout
}

int main(void) {
    test_info();
    test_error();
    return TEST_REPORT();
}
