/* Reads caves, one after the other, from the text described in README.md. */
#ifndef RKCAVES_H
#define RKCAVES_H

#include "rock.h"

#define CAVE_NAME 16    /* capacity, with the final zero */

enum cave_result { CAVE_READ, CAVE_END, CAVE_BAD };

/* next returns a character, or a negative number at the end. */
void caves_from(int (*next)(void));
enum cave_result cave_read(struct game *g, char name[CAVE_NAME]);

/* After CAVE_BAD: what is wrong, and in which line. */
char *cave_error(int *line);

#endif
