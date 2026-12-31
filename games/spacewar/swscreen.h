/* The picture tube: a square of space in the best graphics mode there is.
 * Positions here are quarter units of space, -32768 .. 32767 each way. */
#ifndef SWSCREEN_H
#define SWSCREEN_H

enum ink {
    BLACK, NEEDLE_INK, WEDGE_INK, TORPEDO_INK, STAR_INK, BLAST_INK,
    SKY_INK             /* and three fainter ones after it */
};

/* 0 if no mode works. coarse: 0 for the finest mode, 1 for 640 x 200 at
 * most, 2 for 320 x 200. reduced: at most four colors. */
int screen_open(int coarse, int reduced);
void screen_close(void);        /* leaves an empty text screen */
int screen_x(int x);            /* the pixel of a position */
int screen_y(int y);
int screen_across(void);        /* pixels to 4096 quarter units */
int screen_down(void);
/* Pixels. What leaves the square on one side enters on the other. */
void screen_line(int x0, int y0, int x1, int y1, enum ink ink);
void screen_label(int right, char *text, enum ink ink);    /* three characters beside the square */

#endif
