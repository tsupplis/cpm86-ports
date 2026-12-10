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

/* Keep the scrolling origin until the selection crosses an edge. Move it
 * just far enough to reveal the cell, leaving frozen titles in place. */
static void layout_rows(const View *v, Pane *p)
{
    int i;
    int body = p->height - v->layout.frozen_rows;
    int frozen = v->layout.frozen_rows;
    if (p->row >= frozen) {
        if (p->row < p->top)
            p->top = p->row;
        if (p->row >= p->top + body)
            p->top = p->row - body + 1;
    }
    if (p->top < frozen)
        p->top = frozen;
    p->top = smaller(p->top, ROWS - body);
    for (i = 0; i < p->height; ++i)
        p->rows[i] = i < frozen ? i : p->top + i - frozen;
}

static void layout_columns(const View *v, Pane *p, int reset)
{
    int c, i, start, n, space = p->span - ROW_HEADER;
    for (c = 0; c < v->layout.frozen_cols; ++c) {
        p->cols[c] = c;
        p->widths[c] = v->layout.width[c];
        space -= v->layout.width[c];
    }
    if (!reset) {
        int last = p->cols[p->count - 1];
        if (p->col < c || (p->col >= p->left && p->col <= last))
            return;
        if (p->col == last + 1) {
            /* Slide out exactly one column. Keep the displayed widths of
             * the survivors, even when the incoming column is very wide. */
            for (i = c; i + 1 < p->count; ++i) {
                p->cols[i] = p->cols[i + 1];
                p->widths[i] = p->widths[i + 1];
                space -= p->widths[i];
            }
            ++p->left;
            start = p->col;
            do {
                p->cols[i] = start;
                p->widths[i] = smaller(space, v->layout.width[start++]);
                space -= p->widths[i++];
            } while (start < COLS && v->layout.width[start] <= space);
            p->count = i;
            return;
        }
    }
    start = p->left < c ? c : p->left;
    if (p->col >= c && p->col < start)
        start = p->col;
    while (start + columns_that_fit(v, start, space) <= p->col)
        ++start;
    n = columns_that_fit(v, start, space);
    if (start + n == COLS && (reset || p->col != p->left - 1)) {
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
        p->x = v->split == VERTICAL ? VIEW_COLS / 2 * i : 0;
        /* Reserve a separator only between vertically split panes. */
        p->span = v->split == VERTICAL && !i ? VIEW_COLS / 2 - 1 : VIEW_COLS - p->x;
        p->y = v->split == HORIZONTAL ? 10 * i : 0;
        p->height = v->split == HORIZONTAL ? 9 + i : VIEW_ROWS;
        layout_rows(v, p);
        layout_columns(v, p, 1);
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
        layout_rows(v, other);
        layout_columns(v, other, 0);
    }
    p->row = row;
    p->col = col;
    layout_rows(v, p);
    layout_columns(v, p, 0);
}

void view_move_page(View *v, int direction)
{
    Pane *p = &v->panes[v->active];
    int rows = p->height - v->layout.frozen_rows;
    int next = bounded(p->row + direction * rows, ROWS);
    int delta = next - p->row;
    p->top += delta;
    if (v->split && v->linked)
        v->panes[1 - v->active].top += delta;
    view_select(v, next, p->col);
}

int view_position(const Pane *p, int row, int col, int *y, int *x, int *width)
{
    int i;
    for (i = 0; i < p->height && p->rows[i] != row; ++i)
        ;
    if (i == p->height)
        return 0;
    *y = p->y + 1 + i;
    *x = p->x + ROW_HEADER;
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
    int c, space = (split == VERTICAL ? VIEW_COLS / 2 - 1 : VIEW_COLS) - ROW_HEADER;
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
            return "Width: 4 to 76, or all N";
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
        return "";
    case CMD_SYNC:
        if (!strcmp(arg, "on"))
            v->linked = 1;
        else if (!strcmp(arg, "off"))
            v->linked = 0;
        else
            return "Sync: on or off";
        return "";
    }
    configure(v);
    return "";
}
