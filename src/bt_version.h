#ifndef BT_VERSION_H
#define BT_VERSION_H

/* Version of the ByteTable engine (library), not of the .btbl file format. */
#define BT_VERSION_STRING "0.1.0"

/* Returns a pointer to a static, read-only string. The caller must not free it. */
const char *bt_version(void);

#endif /* BT_VERSION_H */
