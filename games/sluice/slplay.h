/* A session: the levels in order, the lives of the player and the score. */
#ifndef SLPLAY_H
#define SLPLAY_H

#include "sldisp.h"
#include "sllevels.h"

/* Read up to level number first, counted from 1, from the text given to
 * levels_from. */
enum level_result session_start(int first);

struct player {
    /* Waits until time has passed or a key was pressed. Returns the key or 0,
     * and sets ticks to the time since the last call. */
    int (*key)(int *ticks);
    unsigned (*seed)(void);     /* a number for the order of the pipes */
};

/* Play on the opened display until the player quits or the levels end. */
enum level_result session_play(const struct display *display,
                               const struct player *player);

int session_level(void);        /* the number of the last level played */
long session_score(void);

#endif
