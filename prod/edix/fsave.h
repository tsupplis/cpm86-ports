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
/* Publish a closed temporary. FS_CHANGED leaves the temporary in place and
 * writes the version now on disk to conflict (size -1 if it disappeared). */
int fs_replace(const char *temporary, const char *destination,
               const file_stamp *expected, file_stamp *conflict);
int fs_stamp(const char *name, file_stamp *stamp);
/* Exclusively create a sibling of destination and return its path in name.
 * The caller owns the stream and must finish and close it before commit. */
FILE *fs_create(char *name, size_t namesize, const char *destination);
/* 1 installed, 0 I/O failure, FS_CHANGED conflict. On failure the
 * temporary holds the edited copy. A NULL expected skips the version check. */
int fs_commit(const char *temporary, const char *destination,
              const char *keep, const file_stamp *expected);
#endif
