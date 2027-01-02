/* Reads levels, one after the other, from the text described in README.md. */
#ifndef SLLEVELS_H
#define SLLEVELS_H

#include "sluice.h"

#define LEVEL_NAME 15   /* capacity, with the final zero */

enum level_result { LEVEL_READ, LEVEL_END, LEVEL_BAD };

/* next returns a character, or a negative number at the end. */
void levels_from(int (*next)(void));
enum level_result level_read(struct game *g, char name[LEVEL_NAME]);

/* After LEVEL_BAD: what is wrong, and in which line. */
char *level_error(int *line);

#endif
