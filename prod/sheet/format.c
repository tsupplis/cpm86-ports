#include <math.h>
#include <string.h>
#include "format.h"
#include "funcs.h"
#include "formula.h"

int format_at(const NumberFormats *formats, int row, int col)
{
    int style = formats->cell[row][col];
    if (!style)
        style = formats->column[col];
    return style ? style : FMT_GENERAL;
}

static int parse_style(const char *arg)
{
    int base;
    if (!strcmp(arg, "general"))
        return FMT_GENERAL;
    if (!strcmp(arg, "date"))
        return FMT_DATE;
    if (!strncmp(arg, "fixed ", 6)) {
        base = FMT_FIXED;
        arg += 6;
    } else if (!strncmp(arg, "percent ", 8)) {
        base = FMT_PERCENT;
        arg += 8;
    } else
        return 0;
    return *arg >= '0' && *arg <= '6' && !arg[1] ? base + *arg - '0' : 0;
}

const char *format_apply(NumberFormats *formats, int top, int left, int bottom, int right,
                         const char *arg)
{
    int whole = !strncmp(arg, "col ", 4);
    int style = parse_style(whole ? arg + 4 : arg);
    int r;
    if (!style)
        return "Format: [col] general, date, fixed 0..6, or percent 0..6";
    if (whole) {
        memset(formats->column + left, style, right - left + 1);
        top = 0;
        bottom = ROWS - 1;
        style = FMT_INHERIT;
    }
    for (r = top; r <= bottom; ++r)
        memset(formats->cell[r] + left, style, right - left + 1);
    return NULL;
}

static void insert_column(unsigned char *styles, int at)
{
    memmove(styles + at + 1, styles + at, COLS - at - 1);
    styles[at] = FMT_INHERIT;
}

/* Called after a successful cell insertion. A new row uses column defaults;
 * a new column starts in General. Position-only formats beyond the edge drop. */
void format_insert(NumberFormats *formats, int at, int columns)
{
    int r;
    if (columns) {
        insert_column(formats->column, at);
        for (r = 0; r < ROWS; ++r)
            insert_column(formats->cell[r], at);
    } else {
        if (at + 1 < ROWS)
            memmove(formats->cell[at + 1], formats->cell[at], (ROWS - at - 1) * COLS);
        memset(formats->cell[at], FMT_INHERIT, COLS);
    }
}

void format_move_cell(NumberFormats *formats, int row, int col, int destrow, int destcol)
{
    int style = formats->cell[row][col];
    if (!style && formats->column[col] != formats->column[destcol])
        style = format_at(formats, row, col);
    formats->cell[destrow][destcol] = style;
    formats->cell[row][col] = FMT_INHERIT;
}

static void delete_column(unsigned char *styles, int at)
{
    memmove(styles + at, styles + at + 1, COLS - at - 1);
    styles[COLS - 1] = FMT_INHERIT;
}

void format_delete(NumberFormats *formats, int at, int columns)
{
    int r;
    if (columns) {
        delete_column(formats->column, at);
        for (r = 0; r < ROWS; ++r)
            delete_column(formats->cell[r], at);
    } else {
        if (at + 1 < ROWS)
            memmove(formats->cell[at], formats->cell[at + 1], (ROWS - at - 1) * COLS);
        memset(formats->cell[ROWS - 1], FMT_INHERIT, COLS);
    }
}

/* Bound fixed-point conversion before scaling or calling sprintf. The
 * widest column holds 75 digits. Rounding, sign, six decimals and percent
 * fit in the scratch buffer even when the final field overflows by a digit. */
static void decimal_text(char *text, double value, int style)
{
    int percent = style >= FMT_PERCENT;
    int places = style - (percent ? FMT_PERCENT : FMT_FIXED);
    char *point;
    if (fabs(value) >= (percent ? 1e73 : 1e75))
        return;
    if (percent)
        value *= 100;
    sprintf(text, "%.*f", places, value);
    /* Aztec can leave a trailing point when a fraction rounds to zero. */
    if (!places && (point = strchr(text, '.')) != NULL)
        *point = 0;
    if (percent)
        strcat(text, "%");
}

void format_number(char *out, int width, double value, int style)
{
    char text[88];
    int precision = 7, y, m, d;
    text[0] = 0;
    if (style == FMT_GENERAL) {
        do {
            sprintf(text, "%.*g", precision--, value);
        } while (strlen(text) > width && precision);
    } else if (style == FMT_DATE) {
        if (date_parts(value, &y, &m, &d))
            sprintf(text, "%04d-%02d-%02d", y, m, d);
    } else
        decimal_text(text, value, style);
    if (*text && strlen(text) <= width)
        strcpy(out, text);
    else {
        memset(out, '#', width);
        out[width] = 0;
    }
}

/* Include the gutter and alignment in the shared field. Video attributes
 * belong to the painter; report pagination only needs the printable bytes. */
void format_cell(char *out, int width, int r, int c, const NumberFormats *formats)
{
    char field[MAX_WIDTH + 1];
    Cell cell;
    cell_get(r, c, &cell);
    if (cell.kind == NUMBER || cell.kind == FORMULA) {
        if (cell.state == READY)
            format_number(field, width - 1, cell.value, format_at(formats, r, c));
        else
            strcpy(field, cell.state == CIRCLE        ? "#CYCLE"
                          : cell.state == BADREF      ? LOST_REF
                          : cell.state == UNAVAILABLE ? "#N/A"
                                                      : "#ERROR");
    } else
        strcpy(field, cell.text);
    if (strlen(field) >= width && cell.kind != LABEL)
        memset(field, '#', width - 1);
    field[width - 1] = 0;
    sprintf(out, cell.kind == LABEL ? " %-*s" : " %*s", width - 1, field);
}
