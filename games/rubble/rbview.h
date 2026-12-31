/* Draws the game in lines, frame after frame. */
#ifndef RBVIEW_H
#define RBVIEW_H

#include "rubble.h"

int view_open(int reduced);             /* 0 if no graphics mode works; reduced: CGA colors */
void view_draw(const struct game *g);   /* replaces what the last call drew */
void view_message(char *text);          /* in the middle of the screen */
void view_close(void);                  /* leaves an empty text screen */

#endif
