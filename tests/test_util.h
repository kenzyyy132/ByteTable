#ifndef TEST_UTIL_H
#define TEST_UTIL_H

#include <stdio.h>

/* Counters are defined once in test_main.c and shared by all test files. */
extern int g_checks_run;
extern int g_checks_failed;

/* CHECK(cond): count the check; if cond is false, print file:line and the
 * condition text (#cond turns the expression into a string) and continue.
 * do { ... } while (0) makes the macro behave like one statement after if/else. */
#define CHECK(cond)                                                     \
    do {                                                                \
        g_checks_run++;                                                 \
        if (!(cond)) {                                                  \
            g_checks_failed++;                                          \
            fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__,   \
                    #cond);                                             \
        }                                                               \
    } while (0)

/* Every test file exposes one function that runs its checks. */
void test_version(void);
void test_schema(void);
void test_csv(void);
void test_validate(void);
void test_btbl(void);
void test_io(void);

#endif /* TEST_UTIL_H */
