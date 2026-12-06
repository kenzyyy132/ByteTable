#define _POSIX_C_SOURCE 200809L /* mkdtemp, getpid, geteuid */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "btbl.h"
#include "io_util.h"
#include "test_util.h"

static int write_text(const char *path, const char *text)
{
    BtError err;
    return bt_write_file_atomic(path, (const uint8_t *)text, strlen(text), &err);
}

void test_io(void)
{
    char dir[] = "/tmp/bytetable_test_XXXXXX";
    char path[512], tmp_path[600];
    BtError err;
    uint8_t *data;
    size_t len;

    if (mkdtemp(dir) == NULL) {
        fprintf(stderr, "  mkdtemp failed\n");
        CHECK(0);
        return;
    }

    /* write then read back */
    snprintf(path, sizeof path, "%s/a.txt", dir);
    CHECK(write_text(path, "hello\n") == 0);
    CHECK(bt_read_file(path, BT_MAX_FILE_SIZE, &data, &len, &err) == 0);
    CHECK(len == 6 && memcmp(data, "hello\n", 6) == 0 && data[6] == '\0');
    free(data);
    snprintf(tmp_path, sizeof tmp_path, "%s.tmp", path);
    CHECK(access(tmp_path, F_OK) != 0); /* temp file renamed away */

    size_t size = 0;
    CHECK(bt_file_size(path, &size, &err) == 0 && size == 6);

    /* same file: compared by device + inode, not by the path text */
    char other[600];
    snprintf(other, sizeof other, "%s/./a.txt", dir);
    CHECK(bt_same_file(path, other) == 1);
    snprintf(other, sizeof other, "%s/b.txt", dir);
    CHECK(write_text(other, "x") == 0);
    CHECK(bt_same_file(path, other) == 0);
    CHECK(bt_same_file(path, "/no/such/file") == 0);
    unlink(other);

    /* empty file */
    CHECK(write_text(path, "") == 0);
    CHECK(bt_read_file(path, BT_MAX_FILE_SIZE, &data, &len, &err) == 0 && len == 0);
    free(data);

    /* size limit */
    CHECK(write_text(path, "0123456789") == 0);
    CHECK(bt_read_file(path, 5, &data, &len, &err) == -1);
    CHECK(err.code == BT_ERR_LIMIT && data == NULL);

    /* T-IO-01 missing file → IO error with the system message */
    snprintf(path, sizeof path, "%s/missing.csv", dir);
    CHECK(bt_read_file(path, BT_MAX_FILE_SIZE, &data, &len, &err) == -1);
    CHECK(err.code == BT_ERR_IO && strstr(err.message, "No such file") != NULL);

    /* directory is not a regular file */
    CHECK(bt_read_file(dir, BT_MAX_FILE_SIZE, &data, &len, &err) == -1);

    /* T-IO-02 permission denied (skipped as root: root ignores file permissions) */
    snprintf(path, sizeof path, "%s/secret.csv", dir);
    CHECK(write_text(path, "x\n") == 0);
    if (geteuid() != 0) {
        chmod(path, 0);
        CHECK(bt_read_file(path, BT_MAX_FILE_SIZE, &data, &len, &err) == -1);
        CHECK(strstr(err.message, "Permission denied") != NULL);
        chmod(path, 0644);
    } else {
        printf("  (note: T-IO-02 skipped, running as root)\n");
    }
    unlink(path);

    /* write into a directory that does not exist → clean IO error */
    snprintf(path, sizeof path, "%s/no_such_dir/out.btbl", dir);
    CHECK(bt_write_file_atomic(path, (const uint8_t *)"x", 1, &err) == -1 && err.code == BT_ERR_IO);
    /* (T-IO-03 "failed conversion keeps old output" is tested end-to-end in tests/integration.sh) */

    /* btbl_save + btbl_load on a real file; an invalid file leaves old output intact */
    {
        snprintf(path, sizeof path, "%s/t.btbl", dir);
        BtSchema s;
        BtTable t, back;
        BtFileLayout layout;
        CHECK(bt_schema_parse("v:int32", &s, &err) == 0);
        CHECK(bt_table_create(&t, &s, 2, &err) == 0);
        bt_table_cell(&t, 0, 0)->i32 = 7;
        bt_table_cell(&t, 1, 0)->i32 = -7;
        size_t written = 0;
        CHECK(btbl_save(&t, path, &written, &err) == 0);
        CHECK(written == 12 + 3 + 8);
        CHECK(bt_file_size(path, &size, &err) == 0 && size == written);
        CHECK(btbl_load(path, &back, &layout, &err) == 0);
        CHECK(back.row_count == 2 && bt_table_cell(&back, 1, 0)->i32 == -7);
        CHECK(layout.file_size == written);
        bt_table_free(&back);
        bt_table_free(&t);

        /* loading a non-BTBL file fails cleanly */
        snprintf(tmp_path, sizeof tmp_path, "%s/notbtbl.bin", dir);
        CHECK(write_text(tmp_path, "id,name\n1,a\n") == 0);
        CHECK(btbl_load(tmp_path, &back, NULL, &err) == -1 && err.code == BT_ERR_FORMAT);
        unlink(tmp_path);
        unlink(path);
    }

    /* An existing "<path>.tmp" (a symlink, or someone's file) is never written
     * through or replaced: the write fails and every file stays as it was. */
    {
        char victim[600];
        snprintf(path, sizeof path, "%s/out.btbl", dir);
        snprintf(tmp_path, sizeof tmp_path, "%s.tmp", path);
        snprintf(victim, sizeof victim, "%s/victim.txt", dir);
        CHECK(write_text(victim, "keep me\n") == 0);
        CHECK(symlink(victim, tmp_path) == 0);
        CHECK(bt_write_file_atomic(path, (const uint8_t *)"new", 3, &err) == -1 && err.code == BT_ERR_IO);
        CHECK(bt_read_file(victim, BT_MAX_FILE_SIZE, &data, &len, &err) == 0);
        CHECK(len == 8 && memcmp(data, "keep me\n", 8) == 0);
        free(data);
        CHECK(access(path, F_OK) != 0); /* nothing created */
        unlink(tmp_path);

        CHECK(write_text(tmp_path, "notes") == 0); /* a regular file at the temp path */
        CHECK(bt_write_file_atomic(path, (const uint8_t *)"new", 3, &err) == -1);
        CHECK(bt_read_file(tmp_path, BT_MAX_FILE_SIZE, &data, &len, &err) == 0 && len == 5);
        free(data);
        unlink(tmp_path);
        unlink(victim);
        CHECK(bt_write_file_atomic(path, (const uint8_t *)"new", 3, &err) == 0); /* path free again */
        unlink(path);
    }

    /* a replaced file keeps its permission bits (a private 0600 file stays private) */
    {
        struct stat st;
        snprintf(path, sizeof path, "%s/private.btbl", dir);
        CHECK(write_text(path, "old") == 0);
        chmod(path, 0600);
        CHECK(write_text(path, "new data") == 0);
        CHECK(stat(path, &st) == 0 && (st.st_mode & 0777) == 0600);
        unlink(path);
    }

    /* a FIFO is refused at once (opening it normally waits for a writer forever) */
    snprintf(path, sizeof path, "%s/pipe.csv", dir);
    if (mkfifo(path, 0600) == 0) {
        CHECK(bt_read_file(path, BT_MAX_FILE_SIZE, &data, &len, &err) == -1);
        CHECK(err.code == BT_ERR_IO && strstr(err.message, "not a regular file") != NULL);
        unlink(path);
    }

    snprintf(path, sizeof path, "%s/a.txt", dir);
    unlink(path);
    rmdir(dir);
}
