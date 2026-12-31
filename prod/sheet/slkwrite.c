#include <stdio.h>
#include <string.h>
#include "sheet.h"
#include "sylk.h"
#include "overlay.h"

/* Overlay statics need an initializer: see tools/test-overlays.py. */
static char save_error[60] = "";

static void write_layout(FILE *f, const SheetLayout *layout)
{
    int first, last;
    fputs("ID;PSHEET2", f);
    if (layout->frozen_rows || layout->frozen_cols)
        fprintf(f, ";ZFREEZE %d %d", layout->frozen_rows, layout->frozen_cols);
    fputs("\n", f);
    for (first = 0; first < COLS; first = last + 1) {
        for (last = first; last + 1 < COLS && layout->width[last + 1] == layout->width[first]; ++last)
            ;
        if (layout->width[first] != DEFAULT_WIDTH)
            fprintf(f, "F;W%d %d %d\n", first + 1, last + 1, layout->width[first]);
    }
}

/* SYLK fixed and percent formats use their native decimal count. For a
 * VisiCalc date, retain the serial and mark the epoch in a Sheet extension.
 * A reader ignoring that field can still recover the original number. */
static void write_style(FILE *f, int style)
{
    if (style == FMT_DATE)
        fputs("FG0G;ZDATE1979\n", f);
    else if (style == FMT_GENERAL)
        fputs("FG0G\n", f);
    else if (style >= FMT_PERCENT)
        fprintf(f, "F%%%dG\n", style - FMT_PERCENT);
    else
        fprintf(f, "FF%dG\n", style - FMT_FIXED);
}

static void write_formats(FILE *f, const NumberFormats *formats)
{
    int r, c;
    for (c = 0; c < COLS; ++c) {
        if (formats->column[c]) {
            fprintf(f, "F;C%d;", c + 1);
            write_style(f, formats->column[c]);
        }
    }
    for (r = 0; r < ROWS; ++r)
        for (c = 0; c < COLS; ++c) {
            if (formats->cell[r][c]) {
                fprintf(f, "F;Y%d;X%d;", r + 1, c + 1);
                write_style(f, formats->cell[r][c]);
            }
        }
}

static int write_cells(FILE *f)
{
    int row;
    unsigned cursor;
    char expr[512], decoded[TEXTLEN + 1], *p;
    Cell c;
    for (row = 0; row < ROWS; row++) {
        cursor = 0;
        while (cell_next(row, &cursor, &c)) {
            fprintf(f, "C;Y%d;X%d;", row + 1, c.col + 1);
            if (c.kind == FORMULA) {
                /* Also try the return trip: an expanded SYLK expression
                 * must still fit a Sheet cell when this file is reopened. */
                if (!formula_syntax(c.text) ||
                    !convert_expr(c.text, expr, sizeof(expr), SYLK_WRITE, row, c.col) ||
                    !convert_expr(expr, decoded, sizeof(decoded), SYLK_READ, row, c.col)) {
                    formula_write_address(decoded, row, c.col, 0);
                    sprintf(save_error, "Cannot save formula in %s", decoded);
                    return 0;
                }
                fprintf(f, "E%s", expr);
            } else if (c.kind == NUMBER)
                fprintf(f, "K%s", c.text);
            else {
                fputs("K\"", f);
                for (p = c.text; *p; p++) {
                    if (*p == ';' || *p == '"')
                        fputc(*p, f);
                    fputc(*p, f);
                }
                fputc('"', f);
            }
            fputs("\n", f);
        }
    }
    fputs("E\n", f);
    return !ferror(f);
}

const char *write_sylk(WriteRequest *request)
{
    FILE *f = request->file;
    save_error[0] = 0;
    write_layout(f, request->layout);
    write_formats(f, request->formats);
    if (!write_cells(f))
        return save_error[0] ? save_error : "Cannot write worksheet";
    return NULL;
}
