#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "sheet.h"
#include "formula.h"

int formula_decimal(const char **at, double *value)
{
    const char *s = *at, *first = s;
    int digits = 0;
    while (isdigit(*s)) {
        ++s;
        ++digits;
    }
    if (*s == '.') {
        ++s;
        while (isdigit(*s)) {
            ++s;
            ++digits;
        }
    }
    if (!digits)
        return 0;
    if (toupper(*s) == 'E') {
        ++s;
        if (*s == '+' || *s == '-')
            ++s;
        if (!isdigit(*s))
            return 0;
        while (isdigit(*s))
            ++s;
    }
    *value = atof(first);
    *at = s;
    return !isinf(*value) && !isnan(*value);
}

int formula_range(const char **at)
{
    if (**at == ':')
        ++*at;
    else if (!strncmp(*at, "...", 3))
        *at += 3;
    else
        return 0;
    return 1;
}

int formula_address(const char **at, int *row, int *col, int *fixed)
{
    int r = 0, c, flags = 0;
    const char *s = *at;
    if (*s == '$') {
        flags |= FIX_COL;
        ++s;
    }
    if (!isalpha(*s))
        return 0;
    c = toupper(*s++) - 'A';
    if (*s == '$') {
        flags |= FIX_ROW;
        ++s;
    }
    while (isdigit(*s)) {
        r = r * 10 + (*s++ - '0');
        if (r > ROWS)
            return 0;
    }
    if (!r || c < 0 || c >= COLS)
        return 0;
    if (fixed)
        *fixed = flags;
    *row = r - 1;
    *col = c;
    *at = s;
    return 1;
}

/* Keep the original token width when moving a padded reference. Insertion
 * preflights the final packed size and relies on records never shrinking. */
static void write_address(char *out, int row, int col, int fixed, int width)
{
    char *digits = out;
    if (fixed & FIX_COL)
        *digits++ = '$';
    *digits++ = 'A' + col;
    if (fixed & FIX_ROW)
        *digits++ = '$';
    width -= digits - out;
    sprintf(digits, "%0*d", width > 0 ? width : 1, row + 1);
}

void formula_write_address(char *out, int row, int col, int fixed)
{
    write_address(out, row, col, fixed, 0);
}

typedef struct {
    const char *start, *end;
    int row, col, fixed;
} Address;

static int scan_address(const char *s, Address *a)
{
    a->start = s;
    if (!formula_address(&s, &a->row, &a->col, &a->fixed))
        return 0;
    a->end = s;
    return 1;
}

/* Return the second endpoint, retaining the original separator and spacing
 * for output. A scalar reference is treated as a one-cell rectangle. */
static int range_end(const Address *a, Address *b)
{
    const char *s = a->end;
    while (*s == ' ')
        ++s;
    if (*s == '~')
        ++s;
    else if (!formula_range(&s))
        return 0;
    while (*s == ' ')
        ++s;
    return scan_address(s, b);
}

static void displace(Address *a, const SheetEdit *e)
{
    if (e->kind == EDIT_COPY) {
        if (!(a->fixed & FIX_ROW))
            a->row += e->dr;
        if (!(a->fixed & FIX_COL))
            a->col += e->dc;
    } else {
        if (a->row >= e->top)
            a->row += e->dr;
        if (a->col >= e->left)
            a->col += e->dc;
    }
}

/* Clip the deleted coordinate out of an inclusive interval. An interval
 * consisting solely of the deleted coordinate becomes a lost reference. */
static int delete_coordinate(int *first, int *last, int at)
{
    if (*first == at && *last == at)
        return 0;
    if (*first > at)
        --*first;
    if (*last >= at)
        --*last;
    return 1;
}

static const char *map_targets(Address *a, Address *b, const SheetEdit *e)
{
    int live;
    if (e->kind == EDIT_DELETE) {
        if (e->dr)
            live = delete_coordinate(&a->row, &b->row, e->top);
        else
            live = delete_coordinate(&a->col, &b->col, e->left);
        if (!live)
            a->row = b->row = -1;
    } else if (e->kind == EDIT_MOVE) {
        if (b->row < e->top || a->row > e->bottom || b->col < e->left || a->col > e->right)
            return NULL;
        if (a->row < e->top || b->row > e->bottom || a->col < e->left || b->col > e->right)
            return "Move crosses a referenced range";
        a->row += e->dr;
        b->row += e->dr;
        a->col += e->dc;
        b->col += e->dc;
    } else {
        displace(a, e);
        displace(b, e);
        if (a->row < 0 || a->row >= ROWS || a->col < 0 || a->col >= COLS ||
            b->row < 0 || b->row >= ROWS || b->col < 0 || b->col >= COLS)
            return "Formula exceeds worksheet";
    }
    return NULL;
}

static int append_text(char **out, int *room, const char *s, int length)
{
    if (length > *room)
        return 0;
    memcpy(*out, s, length);
    *out += length;
    *room -= length;
    return 1;
}

static int append_address(char **out, int *room, const Address *newpos, const Address *old)
{
    char text[TEXTLEN + 1];
    if (newpos->row < 0)
        return append_text(out, room, LOST_REF, sizeof(LOST_REF) - 1);
    if (newpos->row == old->row && newpos->col == old->col)
        return append_text(out, room, old->start, old->end - old->start);
    write_address(text, newpos->row, newpos->col, old->fixed, old->end - old->start);
    return append_text(out, room, text, strlen(text));
}

/* Treat both endpoints as one range. A mixed-reference copy can move
 * one endpoint past the fixed endpoint even when both are on the sheet. */
const char *formula_edit(const char *scan, char *out, const SheetEdit *e)
{
    const char *start, *error;
    Address first, last, a, b;
    int pair, room = TEXTLEN;
    double value;
    while (*scan) {
        start = scan;
        if (isdigit(*scan) || *scan == '.') {
            if (!formula_decimal(&scan, &value) && scan == start)
                ++scan;
        } else if (scan_address(scan, &first)) {
            pair = range_end(&first, &last);
            if (!pair)
                last = first;
            a = first;
            b = last;
            error = map_targets(&a, &b, e);
            if (error)
                return error;
            if (pair && e->kind == EDIT_COPY && (a.row > b.row || a.col > b.col))
                return "Copy would reverse a range";
            if (!append_address(&out, &room, &a, &first) ||
                (pair && (!append_text(&out, &room, first.end, last.start - first.end) ||
                          !append_address(&out, &room, &b, &last))))
                return "Edited formula too long";
            scan = last.end;
            continue;
        } else if (isalpha(*scan)) {
            while (isalnum(*scan))
                ++scan;
        } else
            ++scan;
        if (!append_text(&out, &room, start, scan - start))
            return "Edited formula too long";
    }
    *out = 0;
    return NULL;
}

int formula_copy(const char *source, char *out, int dr, int dc)
{
    SheetEdit e;
    e.kind = EDIT_COPY;
    e.dr = dr;
    e.dc = dc;
    return !formula_edit(source, out, &e);
}

int formula_insert(const char *source, char *out, int at, int columns)
{
    SheetEdit e;
    e.kind = EDIT_INSERT;
    e.top = e.left = at;
    e.dr = !columns;
    e.dc = columns;
    return !formula_edit(source, out, &e);
}
