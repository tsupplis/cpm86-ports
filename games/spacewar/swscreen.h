/* The picture tube: a square of space in the best graphics mode there is.
 * Positions here are quarter units of space, -32768 .. 32767 each way. */
#ifndef SWSCREEN_H
#define SWSCREEN_H

enum ink {
    BLACK, NEEDLE_INK, WEDGE_INK, TORPEDO_INK, STAR_INK, BLAST_INK,
    SKY_INK             /* and three fainter ones after it */
};

int screen_open(int reduced);   /* 0 if no mode works; reduced: at most four colors */
void screen_close(void);        /* leaves an empty text screen */
int screen_x(int x);            /* the pixel of a position */
int screen_y(int y);
int screen_across(void);        /* pixels to 4096 quarter units */
int screen_down(void);
void screen_line(int x0, int y0, int x1, int y1, enum ink ink);     /* pixels */
void screen_label(int right, char *text, enum ink ink);    /* three characters beside the square */

#endif
