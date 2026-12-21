#ifndef BTBL_H
#define BTBL_H

/* BTBL v1 binary table format (see docs/BINARY_FORMAT.md).
 * Writer: BtTable -> bytes -> file.   Reader: file -> bytes -> BtTable. */

#include <stddef.h>
#include <stdint.h>

#include "bt_error.h"
#include "table.h"

#define BTBL_MAGIC "BTBL"
#define BTBL_VERSION 1
#define BTBL_HEADER_SIZE 12

/* Where each part of a .btbl file lives (byte offsets). Filled by the reader
 * and used by the CLI "info" command and the GUI hex viewer. */
typedef struct {
    size_t file_size;
    size_t header_size;   /* always 12 */
    size_t schema_size;   /* bytes of all column descriptors */
    size_t records_size;  /* bytes of all rows */
} BtFileLayout;

/* Encode the table into a new heap buffer (*out_data, caller frees).
 * The exact size is computed first (with overflow checks), then filled. */
int btbl_encode(const BtTable *t, uint8_t **out_data, size_t *out_len, BtError *err);

/* Encode and write safely to path (temp file + fsync + rename).
 * *out_size (may be NULL) receives the number of bytes written. */
int btbl_save(const BtTable *t, const char *path, size_t *out_size, BtError *err);

/* Decode bytes into *out (caller frees with bt_table_free). Every read is
 * bounds-checked; invalid or truncated data gives BT_ERR_FORMAT.
 * layout may be NULL. */
int btbl_decode(const uint8_t *data, size_t len, BtTable *out,
                BtFileLayout *layout, BtError *err);

/* Read a file and decode it. layout may be NULL. */
int btbl_load(const char *path, BtTable *out, BtFileLayout *layout, BtError *err);

/* Valid indices only. A field includes its length prefix, if present. */
size_t btbl_field_size(const BtTable *t, size_t row, size_t col);

/* Size in bytes of one row in the file (used by the hex viewer). */
size_t btbl_row_size(const BtTable *t, size_t row);

/* Format up to 16 bytes as one hex-dump line into out (cap >= 80):
 * "00000010  65 00 00 00 05 00 41 68  6d 65 64 5a 00 00 00 66  |e.....Ahmed.Z...f|" */
void bt_hex_line(const uint8_t *data, size_t len, size_t offset, char *out, size_t cap);

#endif /* BTBL_H */
