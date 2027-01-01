/* A screen laid out for 320 x 200 pixels and 40 x 25 text cells, on the
 * graphics mode the machine has: VGA, EGA or CGA as it is, a Hercules card
 * in the middle of its 720 x 348 with two pixels for one across and three
 * lines for two down. Colors are those of the mode; 0 is black. */
#ifndef BOARD_H
#define BOARD_H

#define BOARD_WIDTH 320
#define BOARD_COLUMNS 40

int board_open(int reduced);    /* colors: 16, 4 or 2; 0 if no mode works. reduced: at most 4 */
void board_close(void);         /* leaves an empty text screen */
/* With 4 colors: 1 green, 2 red and 3 yellow, for cyan, magenta and white. */
void board_warm(void);
void board_fill(int left, int top, int right, int bottom, int color);
void board_box(int left, int top, int right, int bottom, int color);    /* its outline */
/* A row of pixels, one color each; at most BOARD_WIDTH. */
void board_row(int left, int y, const unsigned char *pixels, int count);
/* Text in 8 x 8 cells on a ground of one color, cut at the right edge.
 * column: from 0. */
void board_text(int column, int row, char *text, int color, int ground);

#endif
