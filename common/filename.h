#ifndef FILENAME_H
#define FILENAME_H
/* Nonzero for one 8.3 file, with an optional user area and drive. */
int fs_valid_name(const char *name);
/* Nonzero when both names, omitted parts resolved, are the same file. */
int fs_same(const char *a, const char *b);
#endif
