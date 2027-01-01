/* The graphics mode of a game: 320 x 200, 640 x 200 or
 * 640 x 350 on VGA and EGA, 320 x 200 on CGA, 720 x 348 on a Hercules card. */
#ifndef TUBE_H
#define TUBE_H

struct tube {
    int mode;               /* of gfx_mode */
    int width, height;      /* pixels */
    int columns;            /* of text */
    int colors;             /* 16, 4 or 2 */
};

enum tube_detail { TUBE_320X200, TUBE_640X200, TUBE_640X350 };

/* Null if no mode works. detail: the most asked for, where it has 16
 * colors. reduced: at most four colors. Color 0 is black; with four colors
 * 1 is cyan, 2 magenta and 3 white. */
const struct tube *tube_open(enum tube_detail detail, int reduced);
/* The color of an ink, from the table for the colors of the tube. Ink 0 is
 * black; with two colors every other ink is lit. */
int tube_color(const struct tube *tube, const unsigned char *sixteen,
               const unsigned char *four, int ink);
void tube_close(void);      /* leaves an empty text screen */

#endif
