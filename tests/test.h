#pragma once

// A tiny test harness: one header, no library, no registration.
//
// Each tests/test_*.c file is a program whose main() calls its test functions
// and returns TEST_REPORT(). A failed check prints where it is and what it
// got, and the program goes on, so one run shows every failure.

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static int test_check_count = 0;
static int test_failure_count = 0;

// Prints `text` with its control bytes made visible, so a failed check on an
// HTTP head shows where the lines end
static inline void test_print(const char *label, const char *text) {
    fprintf(stderr, "%s\"", label);
    for (const char *c = (text != NULL) ? text : "(NULL)"; *c != '\0'; c++) {
        switch (*c) {
            case '\r': fputs("\\r", stderr); break;
            case '\n': fputs("\\n", stderr); break;
            default:   fprintf(stderr, iscntrl((unsigned char)*c) ? "\\x%02X" : "%c", *c);
        }
    }
    fputc('"', stderr);
}

// Counts a check. Returns true, after printing where it is, if it failed.
static inline int test_failed(int passed, const char *file, int line, const char *expression) {
    test_check_count++;
    if (!passed) {
        test_failure_count++;
        fprintf(stderr, "%s:%d: FAILED: %s", file, line, expression);
    }
    return !passed;
}

static inline void test_check_int(long actual, long expected, const char *file, int line, const char *expression) {
    if (test_failed(actual == expected, file, line, expression)) {
        fprintf(stderr, " is %ld, expected %ld\n", actual, expected);
    }
}

static inline void test_check_str(const char *actual, const char *expected, const char *file, int line, const char *expression) {
    if (test_failed(actual != NULL && strcmp(actual, expected) == 0, file, line, expression)) {
        test_print(" is ", actual);
        test_print(", expected ", expected);
        fputc('\n', stderr);
    }
}

static inline int test_report(const char *file) {
    printf("%s: %d checks, %d failed\n", file, test_check_count, test_failure_count);
    return test_failure_count > 0;
}

// Passes when the condition is true
#define CHECK(condition) \
    do { if (test_failed((condition) != 0, __FILE__, __LINE__, #condition)) fputc('\n', stderr); } while (0)
// Compares two integers, enums included
#define CHECK_INT(actual, expected) test_check_int((long)(actual), (long)(expected), __FILE__, __LINE__, #actual)
// Compares two strings
#define CHECK_STR(actual, expected) test_check_str((actual), (expected), __FILE__, __LINE__, #actual)
// Prints "tests/test_x.c: 12 checks, 0 failed". Returns 0 if every check passed.
#define TEST_REPORT() test_report(__FILE__)
