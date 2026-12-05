/* Test runner: calls each module's test function, prints a summary and
 * returns non-zero if any check failed (so "make test" fails too). */
#include <stdio.h>

#include "test_util.h"

int g_checks_run = 0;
int g_checks_failed = 0;

static void run(const char *name, void (*fn)(void))
{
    int before_failed = g_checks_failed;
    int before_run = g_checks_run;
    fn();
    printf("%-14s %3d checks  %s\n", name, g_checks_run - before_run,
           g_checks_failed == before_failed ? "PASS" : "FAIL");
}

int main(void)
{
    run("version", test_version);
    run("schema", test_schema);
    run("csv", test_csv);
    run("validate", test_validate);
    run("btbl", test_btbl);
    run("io", test_io);

    printf("\n%d checks run, %d failed\n", g_checks_run, g_checks_failed);
    return g_checks_failed == 0 ? 0 : 1;
}
