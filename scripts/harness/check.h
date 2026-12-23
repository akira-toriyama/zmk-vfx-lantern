/* The programs' check: a failed one is counted in fails and said on stderr,
 * and the program goes on; it ends in "fails N" and exits 1 with any. The
 * countdown's, the rule's (policy.c) and the port's programs have one of
 * their own, which also says where it failed. */
#pragma once
#include <stdio.h>

static int fails;
#define CHECK(c, ...)                                                                              \
    do {                                                                                           \
        if (!(c)) {                                                                                \
            fails++;                                                                               \
            fprintf(stderr, "FAIL: " __VA_ARGS__);                                                 \
            fputc('\n', stderr);                                                                   \
        }                                                                                          \
    } while (0)
