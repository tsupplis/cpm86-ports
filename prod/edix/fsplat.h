/* Operations that differ between CP/M (filelen.c) and DOS 1.x (dosfile.c).
 * Only fsave.c and the file tests use them. */
#ifndef FSPLAT_H
#define FSPLAT_H

/* Platform filename identity and same-drive move. A move must never replace
 * an occupied destination, including when restoring a backup. */
int fs_same(const char *a, const char *b);
int fs_move(const char *from, const char *to);
/* On success, length is a byte count or -1 for a record-only kernel. */
int fs_length(const char *name, long *length);
int fs_setlength(const char *name, long length);
#endif
