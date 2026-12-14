#ifndef SCREEN_H
#define SCREEN_H

#include "tree.h"

/* 80 by 24 terminal. The bottom row is reserved for input. */
#define PAGE_ROWS 20
#define INPUT_ROW 23

void screen_open(void);
void screen_close(void);
void screen_draw(const Tree *tree, const char *name, const char *message);
void show_help(void);

/* The caller supplies capacity + 1 bytes. Initial contents are editable.
 * Cancellation leaves scratch contents unspecified. */
int edit_line(const char *label, char *text, int capacity);
int confirm(const char *question);

#endif
