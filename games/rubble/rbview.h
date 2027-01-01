/* Draws the game in lines, frame after frame. */
#ifndef RBVIEW_H
#define RBVIEW_H

#include "rubble.h"
#include "tube.h"

/* 0 if no graphics mode works. detail: the most asked for; reduced: CGA colors. */
int view_open(enum tube_detail detail, int reduced);
void view_draw(const struct game *g);   /* replaces what the last call drew */
void view_message(char *text);          /* in the middle of the screen */
void view_close(void);                  /* leaves an empty text screen */

#endif
