/* The pace of a game: one frame for each tick of the 18.2 Hz clock. */
#ifndef PACE_H
#define PACE_H

#define PACE_PER_SECOND 18

/* Waits until a frame is due and returns how many are: more than one if
 * the machine is too slow to draw them all. */
int pace_frames(void);

#endif
