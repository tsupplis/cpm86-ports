#ifndef FSAVE_H
#define FSAVE_H
#include <stdio.h>

#define FS_NAME 128
#define FS_CHANGED (-1)
typedef struct {
    long size; /* -1 means the name was absent when opened. */
    unsigned long crc;
} file_stamp;

void fs_count(file_stamp *stamp, const char *data, size_t count);
/* Platform filename identity and same-drive move. A move must never replace
 * an occupied destination, including when restoring a backup. */
int fs_same(const char *a, const char *b);
int fs_move(const char *from, const char *to);
/* Query kernel support for a byte count in the final 128-byte record. */
int fs_exact(void);
/* On success, length is a byte count or -1 for a record-only kernel.
 * Pass that value to fs_tail to fingerprint through the correct boundary. */
int fs_length(const char *name, long *length);
int fs_setlength(const char *name, long length);
int fs_tail(file_stamp *stamp, FILE *fp, long remaining);
int fs_stamp(const char *name, file_stamp *stamp);
/* Exclusively create a sibling of destination and return its path in name.
 * The caller owns the stream and must finish and close it before commit. */
FILE *fs_create(char *name, size_t namesize, const char *destination);
typedef struct {
    char backup[FS_NAME]; /* previous version if cleanup or rollback failed */
    file_stamp observed;  /* current version on FS_CHANGED, -1 if absent */
} save_result;

/* Install a closed temporary, optionally keeping the original at keep.
 * Return 1 on installation, FS_CHANGED on version mismatch, 0 on error.
 * Only success consumes the temporary. A NULL expected skips comparison.
 * A nonempty backup names the original left outside its requested path. */
int fs_commit(const char *temporary, const char *destination, const char *keep,
              const file_stamp *expected, save_result *result);
#endif
