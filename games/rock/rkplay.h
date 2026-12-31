/* A session: the caves in order, the lives of the miner and the score. */
#ifndef RKPLAY_H
#define RKPLAY_H

#include "rkcaves.h"
#include "rkdisp.h"

/* Read up to cave number first, counted from 1, from the text given to
 * caves_from. */
enum cave_result session_start(int first);

/* Play on the opened display until the player quits or the caves end.
 * manual: one key per step from standard input, without the clock. */
enum cave_result session_play(const struct display *display, int manual);

int session_cave(void);     /* the number of the last cave played */
long session_score(void);

#endif
