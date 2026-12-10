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
/* A negative length requests the entire record stream on classic CP/M. */
int fs_exact(void);
int fs_length(const char *name, long *length);
int fs_setlength(const char *name, long length);
int fs_tail(file_stamp *stamp, FILE *fp, long remaining);
int fs_replace(const char *temporary, const char *destination,
               const file_stamp *expected, file_stamp *conflict);
int fs_stamp(const char *name, file_stamp *stamp);
FILE *fs_create(char *name, size_t namesize, const char *destination);
/* 1 installed, 0 I/O failure, FS_CHANGED conflict. On failure the
 * temporary holds the edited copy. A NULL expected skips the version check. */
int fs_commit(const char *temporary, const char *destination,
              const char *keep, const file_stamp *expected);
#endif
