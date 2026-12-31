#ifndef FSAVE_H
#define FSAVE_H
#include <stdio.h>

#define FS_NAME 128
#define FS_CHANGED (-1)
typedef struct {
    long size; /* -1 means the name was absent when opened. */
    unsigned long crc;
} file_stamp;

int fs_valid_name(const char *name);
int fs_same(const char *a, const char *b);
void fs_count(file_stamp *stamp, const char *data, size_t count);
/* Add the bytes that follow the descriptor's position to the stamp. The
 * stream must be unread, and must be rewound before it is read. */
int fs_count_file(file_stamp *stamp, FILE *fp);
int fs_stamp(const char *name, file_stamp *stamp);
/* Reserve a sibling on the destination drive using exclusive creation.
 * On success name receives its path. The caller owns the open stream and
 * must close it before commit. */
FILE *fs_create(char *name, size_t namesize, const char *destination);
/* 1 installed, 0 I/O failure, FS_CHANGED conflict. On failure the
 * temporary holds the edited copy. The caller supplies FS_NAME bytes for
 * backup, set to an empty string unless the old version remains there.
 * A NULL expected skips the version check. */
int fs_commit(const char *temporary, const char *destination,
              const file_stamp *expected, char *backup);
#endif
