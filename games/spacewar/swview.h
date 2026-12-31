/* Draws the objects of the game, frame after frame. */
#ifndef SWVIEW_H
#define SWVIEW_H

#include "spacewar.h"

void view_open(void);                   /* on an open screen */
void view_draw(const struct game *g);   /* replaces what the last call drew */
void view_scores(const struct game *g);

#endif
