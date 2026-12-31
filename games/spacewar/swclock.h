/* The pace of the game: FRAMES_PER_SECOND frames. */
#ifndef SWCLOCK_H
#define SWCLOCK_H

/* Waits until a frame is due and returns how many are: more than one if
 * the machine is too slow to draw them all. */
int clock_frames(void);

#endif
