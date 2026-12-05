#include <string.h>

#include "bt_version.h"
#include "test_util.h"

/* Sanity test: proves the test binary links against libbytetable.a. */
void test_version(void)
{
    const char *v = bt_version();
    CHECK(v != NULL);
    CHECK(strcmp(v, "0.1.0") == 0);
}
