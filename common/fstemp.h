#ifndef FSTEMP_H
#define FSTEMP_H
#include <stdio.h>
/* Open a new FSnnnn.TMP in the destination's user area and drive. The
 * caller owns the stream and the file. Returns NULL on failure, with an
 * empty name unless the file could not be removed. */
FILE *fs_create(char *name, size_t namesize, const char *destination);
#endif
