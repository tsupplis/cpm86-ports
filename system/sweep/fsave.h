#ifndef FSAVE_H
#define FSAVE_H
#include <stdio.h>

#include "copy.h"
typedef struct {
    long size; /* -1 means the name was absent when opened. */
    unsigned long crc;
} file_stamp;

void fs_count(file_stamp *stamp, const char *data, size_t count);
/* A successful read on classic CP/M sets length to -1: read to the
 * last physical record. Newer kernels expose the logical byte length. */
int fs_length(const char *name, long *length);
int fs_setlength(const char *name, long length);
int fs_stamp(const char *name, file_stamp *stamp);

/* Reserve a new temporary in the destination area. The caller owns the
 * stream and the name, including cleanup if copying fails. */
FILE *fs_create(char *name, size_t namesize, const char *destination);

/* report->temporary holds the verified copy on entry. Return a CopyStatus
 * and keep the names of files left on disk current even during rollback. */
int fs_commit(const char *destination, const file_stamp *expected, int previous_flags, int flags,
              const file_stamp *verified, CopyReport *report);
#endif
