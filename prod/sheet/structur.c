/* Structural edits operate on original coordinates until every surviving
 * formula has been rewritten. Cell movement then changes locations only. */
#include <string.h>
#include "overlay.h"

static int inside(const SheetEdit *e, int row, int col)
{
    return row >= e->top && row <= e->bottom && col >= e->left && col <= e->right;
}

static int discarded(const SheetEdit *e, int row, int col)
{
    if (e->kind == EDIT_DELETE)
        return inside(e, row, col);
    return inside(e, row - e->dr, col - e->dc) && !inside(e, row, col);
}

/* Clearing overwritten cells before rewriting formulas releases their
 * storage. Preflight starts with exactly that many bytes available. */
static long discarded_bytes(const SheetEdit *e)
{
    long total = 0;
    unsigned cursor;
    Cell c;
    int r;
    for (r = 0; r < ROWS; ++r) {
        cursor = 0;
        while (cell_next(r, &cursor, &c))
            if (discarded(e, r, c.col))
                total += cell_bytes(&c);
    }
    return total;
}

static const char *rewrite(const SheetEdit *e, long bytes, int commit)
{
    char expr[TEXTLEN + 1];
    const char *error;
    unsigned cursor;
    Cell c;
    int r, delta;
    for (r = 0; r < ROWS; ++r) {
        cursor = 0;
        while (cell_next(r, &cursor, &c)) {
            if (c.kind != FORMULA || discarded(e, r, c.col))
                continue;
            error = formula_edit(c.text, expr, e);
            if (error)
                return error;
            delta = (int)strlen(expr) - (int)strlen(c.text);
            bytes += delta;
            if (bytes > (long)CELL_BYTES)
                return "Worksheet full during edit";
            if (commit && strcmp(c.text, expr)) {
                strcpy(c.text, expr);
                cell_put(r, c.col, &c);
                cursor += delta;
            }
        }
    }
    return NULL;
}

static void clear_destinations(const SheetEdit *e)
{
    int r, c, dy = 0, dx = 0;
    if (e->kind == EDIT_MOVE) {
        dy = e->dr;
        dx = e->dc;
    }
    for (r = e->top + dy; r <= e->bottom + dy; ++r)
        for (c = e->left + dx; c <= e->right + dx; ++c)
            if (discarded(e, r, c))
                cells_clear_rect(r, c, 1, 1);
}

/* Traverse away from the destination, like memmove. Each target has
 * already been cleared or vacated, even when the rectangles overlap. */
static void move_cells(const SheetEdit *e, NumberFormats *formats)
{
    Cell c;
    int i, j, row, col, r, dest;
    for (i = 0; i <= e->bottom - e->top; ++i) {
        row = e->dr > 0 ? e->bottom - i : e->top + i;
        r = row + e->dr;
        for (j = 0; j <= e->right - e->left; ++j) {
            col = e->dc > 0 ? e->right - j : e->left + j;
            dest = col + e->dc;
            cell_get(row, col, &c);
            if (c.kind != BLANK) {
                cells_clear_rect(row, col, 1, 1);
                cell_put(r, dest, &c);
            }
            format_move_cell(formats, row, col, r, dest);
        }
    }
}

const char *apply_edit(const SheetEdit *e, NumberFormats *formats)
{
    long bytes;
    const char *error;
    if (e->kind == EDIT_MOVE) {
        if (e->top + e->dr < 0 || e->bottom + e->dr >= ROWS ||
            e->left + e->dc < 0 || e->right + e->dc >= COLS)
            return "Move exceeds worksheet";
        if (!e->dr && !e->dc)
            return NULL;
    }
    bytes = (long)cells_used() - discarded_bytes(e);
    error = rewrite(e, bytes, 0);
    if (error)
        return error;
    clear_destinations(e);
    /* Same surviving formulas, order and starting capacity as preflight. */
    rewrite(e, bytes, 1);
    if (e->kind == EDIT_MOVE)
        move_cells(e, formats);
    else {
        int at = e->dc ? e->left : e->top;
        cells_close_axis(at, e->dc != 0);
        format_delete(formats, at, e->dc != 0);
    }
    return NULL;
}

/* A structural insert only moves coordinates towards the edge. Check every
 * affected formula and the final packed size before changing any records. */
const char *apply_insert(int at, int columns)
{
    int r, pass, delta;
    unsigned cursor;
    unsigned long bytes = cells_used();
    Cell c;
    char expr[TEXTLEN + 1];
    for (pass = 0; pass < 2; pass++) {
        for (r = 0; r < ROWS; r++) {
            cursor = 0;
            while (cell_next(r, &cursor, &c)) {
                if ((columns && c.col == COLS - 1) || (!columns && r == ROWS - 1))
                    return "Insert would discard an occupied cell";
                if (c.kind == FORMULA) {
                    if (!formula_insert(c.text, expr, at, columns))
                        return "Insert would exceed a formula limit";
                    delta = (int)strlen(expr) - (int)strlen(c.text);
                    if (!pass)
                        bytes += delta;
                    else if (strcmp(expr, c.text)) {
                        strcpy(c.text, expr);
                        cell_put(r, c.col, &c);
                        cursor += delta;
                    }
                }
            }
        }
        if (bytes > CELL_BYTES)
            return "Worksheet full";
    }
    cells_open_axis(at, columns);
    return NULL;
}
