/* POSIX feature macro: needed for fsync and friends when compiling with -std=c17. */
#define _POSIX_C_SOURCE 200809L

#include "io_util.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int bt_read_file(const char *path, size_t max_size,
                 uint8_t **out_data, size_t *out_len, BtError *err)
{
    *out_data = NULL;
    *out_len = 0;

    /* O_NONBLOCK: opening a FIFO (named pipe) would otherwise wait forever for
     * a writer. The S_ISREG check below rejects it; for a regular file the
     * flag has no effect and is cleared again after that check. */
    int fd = open(path, O_RDONLY | O_NONBLOCK);
    if (fd < 0) {
        /* Read errno immediately, before any other call can change it. */
        bt_error_set(err, BT_ERR_IO, 0, -1, "cannot open '%s': %s", path, strerror(errno));
        return -1;
    }

    struct stat st;
    if (fstat(fd, &st) < 0) {
        bt_error_set(err, BT_ERR_IO, 0, -1, "cannot stat '%s': %s", path, strerror(errno));
        close(fd);
        return -1;
    }
    if (!S_ISREG(st.st_mode)) {
        bt_error_set(err, BT_ERR_IO, 0, -1, "'%s' is not a regular file", path);
        close(fd);
        return -1;
    }
    int flags = fcntl(fd, F_GETFL);
    if (flags >= 0)
        fcntl(fd, F_SETFL, flags & ~O_NONBLOCK);
    if ((uintmax_t)st.st_size > (uintmax_t)max_size) {
        bt_error_set(err, BT_ERR_LIMIT, 0, -1, "'%s' is too large (%jd bytes, limit %zu)",
                     path, (intmax_t)st.st_size, max_size);
        close(fd);
        return -1;
    }

    /* +1 for the '\0' we add at the end, +1 so the final read() that returns
     * 0 (EOF) has room and we do not double the buffer just to detect EOF.
     * Example: a 5-byte file gets capacity 7; reads fill len = 5, the next
     * read is asked for 7 - 1 - 5 = 1 byte and returns 0 (EOF), data[5] = '\0'.
     * st_size is only a hint: the loop stops at EOF and checks the limit. */
    size_t capacity = (size_t)st.st_size + 2;
    uint8_t *data = malloc(capacity);
    if (data == NULL) {
        bt_error_set(err, BT_ERR_NOMEM, 0, -1, "out of memory reading '%s'", path);
        close(fd);
        return -1;
    }

    size_t len = 0;
    for (;;) {
        if (len + 1 == capacity) { /* buffer full (keep room for '\0'): grow */
            if (capacity > max_size) {
                bt_error_set(err, BT_ERR_LIMIT, 0, -1, "'%s' grew beyond the %zu byte limit",
                             path, max_size);
                free(data);
                close(fd);
                return -1;
            }
            size_t new_capacity = capacity * 2;
            uint8_t *tmp = realloc(data, new_capacity);
            if (tmp == NULL) { /* original buffer is still valid: free it */
                bt_error_set(err, BT_ERR_NOMEM, 0, -1, "out of memory reading '%s'", path);
                free(data);
                close(fd);
                return -1;
            }
            data = tmp;
            capacity = new_capacity;
        }

        ssize_t n = read(fd, data + len, capacity - 1 - len);
        if (n < 0) {
            if (errno == EINTR)
                continue; /* interrupted by a signal before reading: retry */
            bt_error_set(err, BT_ERR_IO, 0, -1, "read error on '%s': %s", path, strerror(errno));
            free(data);
            close(fd);
            return -1;
        }
        if (n == 0)
            break; /* EOF */
        len += (size_t)n; /* n may be smaller than requested (short read): loop again */
    }

    if (len > max_size) {
        bt_error_set(err, BT_ERR_LIMIT, 0, -1, "'%s' is larger than the %zu byte limit",
                     path, max_size);
        free(data);
        close(fd);
        return -1;
    }

    close(fd); /* read-only fd: close errors cannot lose data */
    data[len] = '\0';
    *out_data = data;
    *out_len = len;
    return 0;
}

int bt_write_all(int fd, const uint8_t *data, size_t len)
{
    size_t done = 0;
    while (done < len) {
        ssize_t n = write(fd, data + done, len - done);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return -1; /* errno describes the error */
        }
        if (n == 0) { /* no progress: avoid an endless loop */
            errno = EIO;
            return -1;
        }
        done += (size_t)n; /* short write: continue with the rest */
    }
    return 0;
}

/* fsync the directory that contains path so the rename itself is durable.
 * Best effort: some filesystems do not support it, so errors are ignored. */
static void sync_parent_dir(const char *path)
{
    char dir[4096];
    const char *slash = strrchr(path, '/');
    if (slash == NULL) {
        strcpy(dir, ".");
    } else {
        size_t n = (size_t)(slash - path);
        if (n == 0)
            n = 1; /* file in "/" */
        if (n >= sizeof dir)
            return;
        memcpy(dir, path, n);
        dir[n] = '\0';
    }
    int dfd = open(dir, O_RDONLY);
    if (dfd >= 0) {
        fsync(dfd);
        close(dfd);
    }
}

int bt_write_file_atomic(const char *path, const uint8_t *data, size_t len,
                         BtError *err)
{
    char tmp_path[4096];
    int written = snprintf(tmp_path, sizeof tmp_path, "%s.tmp", path);
    if (written < 0 || (size_t)written >= sizeof tmp_path) {
        bt_error_set(err, BT_ERR_IO, 0, -1, "output path is too long");
        return -1;
    }

    /* The new file keeps the permissions of the file it replaces (a private
     * 0600 output must not become readable by everyone). */
    struct stat old;
    int keep_mode = stat(path, &old) == 0 && S_ISREG(old.st_mode);

    /* O_EXCL: create a new file or fail. Something already at the temp path is
     * never reused: a symlink there would make us overwrite the file it points
     * to, and a regular file there could be someone's data (even the input). */
    int fd = open(tmp_path, O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (fd < 0) {
        if (errno == EEXIST)
            bt_error_set(err, BT_ERR_IO, 0, -1,
                         "cannot create temporary file '%s': it already exists and is never "
                         "overwritten (move it away or choose another output name)", tmp_path);
        else
            bt_error_set(err, BT_ERR_IO, 0, -1, "cannot create '%s': %s", tmp_path, strerror(errno));
        return -1;
    }
    if (keep_mode && fchmod(fd, old.st_mode & 07777) < 0) {
        bt_error_set(err, BT_ERR_IO, 0, -1, "cannot set permissions of '%s': %s", tmp_path,
                     strerror(errno));
        close(fd);
        unlink(tmp_path);
        return -1;
    }

    if (bt_write_all(fd, data, len) < 0) {
        bt_error_set(err, BT_ERR_IO, 0, -1, "write error on '%s': %s", tmp_path, strerror(errno));
        close(fd);
        unlink(tmp_path);
        return -1;
    }
    /* write() success only means the kernel has the data; fsync asks it to
     * push the data to the storage device. */
    if (fsync(fd) < 0) {
        bt_error_set(err, BT_ERR_IO, 0, -1, "fsync failed on '%s': %s", tmp_path, strerror(errno));
        close(fd);
        unlink(tmp_path);
        return -1;
    }
    if (close(fd) < 0) { /* close can report delayed write errors */
        bt_error_set(err, BT_ERR_IO, 0, -1, "close failed on '%s': %s", tmp_path, strerror(errno));
        unlink(tmp_path);
        return -1;
    }
    /* rename replaces path atomically (same filesystem): readers see either
     * the old complete file or the new complete file, never a partial one. */
    if (rename(tmp_path, path) < 0) {
        bt_error_set(err, BT_ERR_IO, 0, -1, "cannot rename '%s' to '%s': %s",
                     tmp_path, path, strerror(errno));
        unlink(tmp_path);
        return -1;
    }
    sync_parent_dir(path);
    return 0;
}

int bt_same_file(const char *a, const char *b)
{
    struct stat sa, sb;
    if (stat(a, &sa) < 0 || stat(b, &sb) < 0)
        return 0;
    return sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

int bt_file_size(const char *path, size_t *out_size, BtError *err)
{
    struct stat st;
    if (stat(path, &st) < 0) {
        bt_error_set(err, BT_ERR_IO, 0, -1, "cannot stat '%s': %s", path, strerror(errno));
        return -1;
    }
    *out_size = (size_t)st.st_size;
    return 0;
}
