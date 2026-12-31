#ifndef PAINT_H
#define PAINT_H

/* Row painter for an 80 by 24 VT52 console. It keeps a copy of rows
 * 0..INPUT_ROW-1 and sends only what differs. Prompts write INPUT_ROW
 * directly, so that row is always sent. Rows and columns are zero-based. */
#define INPUT_ROW 23
/* Never write column 80: on the last row it scrolls the screen. */
#define LINE_WIDTH 79

enum { NORMAL, TITLE, SELECTED, ACCENT };

/* Erase the screen and the copy. Call before the first paint. */
void paint_clear(void);
/* Show text, at most LINE_WIDTH characters, and blank the rest of the row. */
void paint_line(int row, const char *text, int style);
/* Recolour count columns of a painted row. The copy keeps the row's own
 * style: restore it with a second call before painting the row again. */
void paint_cells(int row, int column, int count, int style);
/* Move rows top..last by one, up if up is nonzero, and blank the freed row. */
void paint_scroll(int top, int last, int up);

#endif
