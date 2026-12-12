#ifndef FORMAT_H
#define FORMAT_H

#include "sheet.h"

/* A zero cell entry inherits its column default. Explicit General can
 * override a formatted column. Blanks may be styled before data entry. */
enum { FMT_INHERIT, FMT_GENERAL, FMT_DATE, FMT_FIXED, FMT_PERCENT = FMT_FIXED + 7 };
typedef struct NumberFormats {
    unsigned char column[COLS];
    unsigned char cell[ROWS][COLS];
} NumberFormats;

int format_at(const NumberFormats *formats, int row, int col);
/* Apply general, date, fixed N, or percent N (0..6). A "col " prefix
 * applies the new default to each selected column and clears its overrides. */
const char *format_apply(NumberFormats *formats, int top, int left, int bottom, int right,
                         const char *arg);
/* Move the effective source style across column defaults, then release the
 * source override. The caller supplies distinct coordinates in overlap-safe order. */
void format_move_cell(NumberFormats *formats, int row, int col, int destrow, int destcol);
void format_delete(NumberFormats *formats, int at, int columns);
void format_insert(NumberFormats *formats, int at, int columns);
/* width is the number of printable positions excluding the gutter, 1..75.
 * out has width+1 bytes. An unrepresentable result occupies the field with #. */
void format_number(char *out, int width, double value, int style);
/* Write exactly width characters plus NUL. Width includes the cell gutter. */
void format_cell(char *out, int width, int row, int col, const NumberFormats *formats);
#endif
