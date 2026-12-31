#ifndef SCREEN_H
#define SCREEN_H

#include "tree.h"

#define PAGE_ROWS 20

void screen_open(void);
void screen_close(void);
void screen_draw(const Tree *tree, const char *name, const char *message);
void show_help(void);

#endif
