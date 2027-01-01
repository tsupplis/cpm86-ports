/* A picture of lines that is drawn again and again. The lines come in
 * groups, one for each thing that moves; showing the next picture erases
 * and draws only the groups that changed. */
#ifndef SKETCH_H
#define SKETCH_H

#define SKETCH_LINES 256        /* in one picture; more are left out */
#define SKETCH_GROUPS 48

/* line: draws on the screen, in pixels; ink 0 erases. */
void sketch_open(void (*line)(int x0, int y0, int x1, int y1, int ink));
void sketch_line(int x0, int y0, int x1, int y1, int ink);
void sketch_group(void);        /* the lines since the last call are one group */
/* Replaces the shown picture. Every picture needs the same number of groups,
 * at most SKETCH_GROUPS, in the same order. A group that an erased line may
 * have crossed is drawn again: one whose lines lie in the rectangle around
 * the erased group, as the coordinates are given to sketch_line. */
void sketch_show(void);

#endif
