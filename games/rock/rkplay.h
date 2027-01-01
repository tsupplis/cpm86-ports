/* A session: the caves in order, the lives of the miner and the score. */
#ifndef RKPLAY_H
#define RKPLAY_H

#include "rkcaves.h"
#include "rkdisp.h"

/* Read up to cave number first, counted from 1, from the text given to
 * caves_from. */
enum cave_result session_start(int first);

/* The keys of UP, RIGHT, DOWN and LEFT, in the order of the commands. */
#define STEP_KEYS "wdsa"

struct player {
    int (*key)(void);       /* waits for the next step: the last key since, or 0 */
    unsigned (*seed)(void); /* a number for the slime of the next cave */
};

/* Play on the opened display until the player quits or the caves end. */
enum cave_result session_play(const struct display *display,
                              const struct player *player);

int session_cave(void);     /* the number of the last cave played */
long session_score(void);

#endif
