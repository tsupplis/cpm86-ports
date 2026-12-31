/* The graphics mode for a game drawn in lines: 320 x 200 on VGA, EGA or
 * CGA, 720 x 348 on a Hercules card. */
#ifndef TUBE_H
#define TUBE_H

struct tube {
    int mode;               /* of gfx_mode */
    int width, height;      /* pixels */
    int columns;            /* of text */
    int colors;             /* 16, 4 or 2 */
};

/* Null if no mode works. reduced: at most four colors. Color 0 is black;
 * with four colors 1 is cyan, 2 magenta and 3 white. */
const struct tube *tube_open(int reduced);
void tube_close(void);      /* leaves an empty text screen */

#endif
