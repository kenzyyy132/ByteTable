#include "bt_version.h"

const char *bt_version(void)
{
    return BT_VERSION_STRING; /* string literal: static lifetime, never modify */
}
