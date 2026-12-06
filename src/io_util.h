#ifndef IO_UTIL_H
#define IO_UTIL_H

/* POSIX file I/O helpers (Tutorial 4). This is the only module that calls
 * open/read/write/fsync/rename. Everything else works on memory buffers. */

#include <stddef.h>
#include <stdint.h>

#include "bt_error.h"

/* Maximum size of any input file we load into memory (decision D5). */
#define BT_MAX_FILE_SIZE ((size_t)64 * 1024 * 1024)

/* Read a whole regular file into a new heap buffer (a directory, FIFO or
 * device is refused without waiting).
 * On success: *out_data owns len+1 bytes (an extra '\0' is added after the
 * data for convenience), *out_len = number of file bytes. Caller frees *out_data.
 * Fails if the file is larger than max_size. Returns 0 or -1 (err filled). */
int bt_read_file(const char *path, size_t max_size,
                 uint8_t **out_data, size_t *out_len, BtError *err);

/* Write exactly len bytes to fd, retrying short writes and EINTR.
 * Returns 0, or -1 with errno set. */
int bt_write_all(int fd, const uint8_t *data, size_t len);

/* Safely replace path with data: write "<path>.tmp", fsync, close, rename.
 * If anything fails the temp file is removed and an existing file at path
 * is left unchanged. If "<path>.tmp" already exists (file or symlink) it is
 * not touched and the call fails. A replaced file keeps its permission bits;
 * a new file gets 0644 minus the umask. Returns 0 or -1 (err filled). */
int bt_write_file_atomic(const char *path, const uint8_t *data, size_t len,
                         BtError *err);

/* Do a and b name the same existing file (same device and inode, so "a.csv"
 * and "./a.csv" match)? Returns 1 if yes, 0 if not or if either is missing.
 * Used to refuse "convert x.csv x.csv", which would replace the input. */
int bt_same_file(const char *a, const char *b);

/* Size of a file in bytes using stat(). Returns 0 or -1 (err filled). */
int bt_file_size(const char *path, size_t *out_size, BtError *err);

#endif /* IO_UTIL_H */
