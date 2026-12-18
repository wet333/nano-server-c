#ifndef TESTS_TEST_H
#define TESTS_TEST_H

// A tiny test harness: one header, no library, no registration.
//
// Each tests/test_*.c file is a program with its own main(): it calls its
// test functions, then returns TEST_REPORT(), which prints one summary line
// and is 0 when every check passed. A failed check prints where it is and
// what it got, and the program goes on, so one run shows every failure.
// `make test` builds and runs every program, from the project root.
//
// Include this header from one .c file only: its counters are `static`.

#include <stdio.h>
#include <string.h>

static int test_check_count = 0;
static int test_failure_count = 0;

// Prints `text` with \r, \n, \t and other control bytes made visible, so a
// failed check on an HTTP head shows where the lines end
static inline void test_print_escaped(const char *text) {
    if (text == NULL) {
        fputs("NULL", stderr);
        return;
    }

    fputc('"', stderr);
    for (const unsigned char *c = (const unsigned char *)text; *c != '\0'; c++) {
        switch (*c) {
            case '\r': fputs("\\r", stderr); break;
            case '\n': fputs("\\n", stderr); break;
            case '\t': fputs("\\t", stderr); break;
            case '"':  fputs("\\\"", stderr); break;
            default:
                if (*c < 0x20 || *c == 0x7F) {
                    fprintf(stderr, "\\x%02X", *c);
                } else {
                    fputc(*c, stderr);
                }
        }
    }
    fputc('"', stderr);
}

static inline void test_check(int passed, const char *file, int line, const char *expression) {
    test_check_count++;
    if (!passed) {
        test_failure_count++;
        fprintf(stderr, "%s:%d: FAILED: %s\n", file, line, expression);
    }
}

static inline void test_check_int(long actual, long expected, const char *file, int line,
                                  const char *expression) {
    test_check_count++;
    if (actual != expected) {
        test_failure_count++;
        fprintf(stderr, "%s:%d: FAILED: %s is %ld, expected %ld\n", file, line, expression, actual, expected);
    }
}

static inline void test_check_str(const char *actual, const char *expected, const char *file, int line,
                                  const char *expression) {
    test_check_count++;
    int equal = (actual == NULL || expected == NULL) ? actual == expected : strcmp(actual, expected) == 0;
    if (!equal) {
        test_failure_count++;
        fprintf(stderr, "%s:%d: FAILED: %s is ", file, line, expression);
        test_print_escaped(actual);
        fputs(", expected ", stderr);
        test_print_escaped(expected);
        fputc('\n', stderr);
    }
}

// CHECK(condition): passes when the condition is true
#define CHECK(condition) test_check((condition) != 0, __FILE__, __LINE__, #condition)

// CHECK_INT(actual, expected): compares two integers, enums included
#define CHECK_INT(actual, expected) \
    test_check_int((long)(actual), (long)(expected), __FILE__, __LINE__, #actual)

// CHECK_STR(actual, expected): compares two strings with strcmp()
#define CHECK_STR(actual, expected) test_check_str((actual), (expected), __FILE__, __LINE__, #actual)

// The last line of main(): prints "tests/test_x.c: 12 checks, 0 failed"
#define TEST_REPORT() test_report(__FILE__)

static inline int test_report(const char *file) {
    printf("%s: %d checks, %d failed\n", file, test_check_count, test_failure_count);
    return (test_failure_count == 0) ? 0 : 1;
}

#endif
