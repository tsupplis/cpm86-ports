#include <ctype.h>
#include <string.h>
#include "view.h"
#include "entry.h"

enum { ONE_PANE, HORIZONTAL, VERTICAL };

static int smaller(int a, int b) { return a < b ? a : b; }

static int bounded(int n, int limit)
{
    if (n < 0)
        return 0;
    return smaller(n, limit - 1);
}

/* At least one scrolling column is always visible. A very wide column
 * is clipped to its pane without changing the configured worksheet width. */
static int columns_that_fit(const View *v, int start, int space)
{
    int c = start;
    while (c < COLS && v->layout.width[c] <= space) {
        space -= v->layout.width[c];
        ++c;
    }
    return c == start ? 1 : c - start;
}

/* Build the row/column maps used by both drawing and hit lookup. Titles
 * fill the leading slots. Rows page in steps of the scrolling body height;
 * columns retain their left edge while the selected cell remains in view. */
static void layout(View *v, Pane *p)
{
    int c, i, start, n, space = p->span - 4;
    int body = p->height - v->layout.frozen_rows;
    int top = v->layout.frozen_rows;
    if (p->row >= top)
        top += (p->row - top) / body * body;
    top = smaller(top, ROWS - body);
    for (i = 0; i < p->height; ++i)
        p->rows[i] = i < v->layout.frozen_rows ? i : top + i - v->layout.frozen_rows;
    for (c = 0; c < v->layout.frozen_cols; ++c) {
        p->cols[c] = c;
        p->widths[c] = v->layout.width[c];
        space -= v->layout.width[c];
    }
    start = p->left < c ? c : p->left;
    if (p->col >= c &&
        (p->col < start || p->col >= start + columns_that_fit(v, start, space))) {
        start = c;
        while (start + (n = columns_that_fit(v, start, space)) <= p->col)
            start += n;
    }
    n = columns_that_fit(v, start, space);
    if (start + n == COLS) {
        while (start > c && start - 1 + columns_that_fit(v, start - 1, space) == COLS)
            --start;
    }
    p->left = start;
    p->count = c + columns_that_fit(v, start, space);
    while (c < p->count) {
        p->cols[c] = start;
        p->widths[c] = smaller(space, v->layout.width[start++]);
        space -= p->widths[c++];
    }
}

static void configure(View *v)
{
    int i;
    for (i = 0; i <= (v->split != ONE_PANE); ++i) {
        Pane *p = &v->panes[i];
        p->x = v->split == VERTICAL ? 40 * i : 0;
        p->span = v->split == VERTICAL ? 39 : 79;
        p->y = v->split == HORIZONTAL ? 10 * i : 0;
        p->height = v->split == HORIZONTAL ? 9 + i : VIEW_ROWS;
        layout(v, p);
    }
}

void layout_defaults(SheetLayout *layout)
{
    int i;
    for (i = 0; i < COLS; ++i)
        layout->width[i] = DEFAULT_WIDTH;
    layout->frozen_rows = layout->frozen_cols = 0;
}

void view_open(View *v)
{
    memset(v, 0, sizeof(*v));
    layout_defaults(&v->layout);
    configure(v);
}

void view_select(View *v, int row, int col)
{
    Pane *p = &v->panes[v->active], *other = &v->panes[1 - v->active];
    if (v->split && v->linked) {
        other->row = bounded(other->row + row - p->row, ROWS);
        other->col = bounded(other->col + col - p->col, COLS);
        layout(v, other);
    }
    p->row = row;
    p->col = col;
    layout(v, p);
}

int view_page(const View *v) { return v->panes[v->active].height - v->layout.frozen_rows; }

int view_position(const Pane *p, int row, int col, int *y, int *x, int *width)
{
    int i;
    for (i = 0; i < p->height && p->rows[i] != row; ++i)
        ;
    if (i == p->height)
        return 0;
    *y = p->y + 1 + i;
    *x = p->x + 4;
    for (i = 0; i < p->count; ++i) {
        if (p->cols[i] == col) {
            *width = p->widths[i];
            return 1;
        }
        *x += p->widths[i];
    }
    return 0;
}

static int titles_fit(int split, int rows, int cols, const int *widths)
{
    int c, space = split == VERTICAL ? 35 : 75;
    for (c = 0; c < cols; ++c)
        space -= widths[c];
    return space >= 4 && rows < (split == HORIZONTAL ? 9 : VIEW_ROWS);
}

/* The saved titles may need the full screen. Ignore an imported freeze
 * that would leave no room to scroll even without a split. */
void view_loaded(View *v)
{
    SheetLayout *layout = &v->layout;
    if (!titles_fit(ONE_PANE, layout->frozen_rows, layout->frozen_cols, layout->width))
        layout->frozen_rows = layout->frozen_cols = 0;
    if (!titles_fit(v->split, layout->frozen_rows, layout->frozen_cols, layout->width)) {
        v->active = 0;
        v->split = ONE_PANE;
    }
    /* A new worksheet opens at A1 in each pane, including linked panes. */
    memset(v->panes, 0, sizeof(v->panes));
    configure(v);
}

const char *view_command(View *v, int id, const char *arg)
{
    Pane *p = &v->panes[v->active];
    int i, width, all, rows, cols, split, proposed[COLS];
    switch (id) {
    case CMD_WIDTH:
        all = strncmp(arg, "all ", 4) == 0;
        if (all)
            arg += 4;
        width = 0;
        while (isdigit(*arg) && width < 100)
            width = width * 10 + (*arg++ - '0');
        if (*arg || width < MIN_WIDTH || width > MAX_WIDTH)
            return "Width: 4 to 75, or all N";
        for (i = 0; i < COLS; ++i)
            proposed[i] = all || i == p->col ? width : v->layout.width[i];
        if (!titles_fit(v->split, v->layout.frozen_rows, v->layout.frozen_cols, proposed))
            return "Frozen columns would fill the pane";
        memcpy(v->layout.width, proposed, sizeof(proposed));
        break;
    case CMD_FREEZE:
        rows = p->row;
        cols = p->col;
        if (!strcmp(arg, "off"))
            rows = cols = 0;
        else if (*arg)
            return "Freeze at the active cell, or use /freeze off";
        if (!titles_fit(v->split, rows, cols, v->layout.width))
            return "Choose fewer title rows or columns";
        v->layout.frozen_rows = rows;
        v->layout.frozen_cols = cols;
        break;
    case CMD_SPLIT:
        if (!strcmp(arg, "h"))
            split = HORIZONTAL;
        else if (!strcmp(arg, "v"))
            split = VERTICAL;
        else if (!strcmp(arg, "off"))
            split = ONE_PANE;
        else
            return "Split: h, v or off";
        if (!titles_fit(split, v->layout.frozen_rows, v->layout.frozen_cols, v->layout.width))
            return "Reduce frozen titles before splitting";
        if (!v->split)
            v->panes[1] = *p;
        if (!split) {
            v->panes[0] = *p;
            v->active = 0;
        }
        v->split = split;
        break;
    case CMD_PANE:
        if (!v->split)
            return "Split the view first";
        v->active = 1 - v->active;
        break;
    case CMD_SYNC:
        if (!strcmp(arg, "on"))
            v->linked = 1;
        else if (!strcmp(arg, "off"))
            v->linked = 0;
        else
            return "Sync: on or off";
        break;
    }
    configure(v);
    return "";
}
