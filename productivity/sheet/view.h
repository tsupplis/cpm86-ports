#ifndef VIEW_H
#define VIEW_H
/* Screen geometry uses zero-based coordinates and keeps lines 22-24 for input.
 * A pane lists the worksheet rows/columns actually visible, including titles. */
#include "sheet.h"
#define VIEW_ROWS 20
#define VIEW_COLS 80
#define ROW_HEADER 4
typedef struct {
    int x, y, height, span, row, col, top, left;
    int rows[VIEW_ROWS], cols[COLS], widths[COLS], count;
} Pane;
typedef struct {
    Pane panes[2];
    int active, split, linked;
    SheetLayout layout;
} View;

void view_open(View *v);
/* After loading into v->layout, reset both cursors to A1 and rebuild their
 * geometry. A split survives if its panes have room for the saved titles. */
void view_loaded(View *v);
void view_select(View *v, int row, int col);
/* Move by one active-pane page (+1 or -1). Linked panes share the row
 * displacement and clamp their own scrolling origins to the sheet. */
void view_move_page(View *v, int direction);
/* On success return the screen row, left edge and displayed width, including
 * the gutter. A zero return means the cell is outside this pane; discard
 * the output coordinates in that case. */
int view_position(const Pane *p, int row, int col, int *y, int *x, int *width);
const char *view_command(View *v, int id, const char *arg);
#endif
