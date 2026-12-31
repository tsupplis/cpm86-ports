/* Storage operations needed by docfile.c. Each platform implements them. */
#ifndef FSAVE_H
#define FSAVE_H
#include <stdio.h>
#define FS_NAME 128
enum save_status { SAVE_OK, SAVE_EXISTS, SAVE_PROTECTED, SAVE_ERROR, SAVE_NO_PATH };

/* Check the spelling against the platform's filename rules. */
int fs_valid(const char *name);
/* Open an existing file for binary reading. length is its byte count, or
 * -1 to read until end of file. NULL with errno ENOENT means it is absent. */
FILE *fs_open(const char *name, long *length);
/* Exclusively create a sibling of destination and return its path in name.
 * On SAVE_OK the caller owns the stream and must close it before fs_finish.
 * Other results leave no file. SAVE_EXISTS means that destination exists and
 * replace is zero. Report a protected destination or a missing directory if
 * the platform can tell. */
int fs_create(FILE **file, char *name, size_t namesize, const char *destination, int replace);
/* Zero if files hold only whole records, so text needs a final Ctrl-Z. */
int fs_exact(void);
/* Complete a closed temporary and check that it holds size bytes. Return
 * nonzero on success. */
int fs_finish(const char *temporary, long size);
/* Delete a temporary. Return zero on success. */
int fs_discard(const char *temporary);
/* Install a finished temporary from the same directory, replacing destination
 * if it exists. SAVE_OK consumes the temporary name. On other results the
 * caller owns the temporary. backup holds FS_NAME bytes. If it is not empty,
 * it names the old file after a failed cleanup or rollback. */
int fs_commit(const char *temporary, const char *destination, char *backup);
#endif
