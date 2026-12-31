#include <math.h>
#include <string.h>
#include "format.h"
#include "funcs.h"
#include "formula.h"

#define SIGNIFICANT 7 /* digits shown by the General format */

int format_at(const NumberFormats *formats, int row, int col)
{
    int style = formats->cell[row][col];
    if (!style)
        style = formats->column[col];
    return style ? style : FMT_GENERAL;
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

/* Write a value from 1 up to ten million to seven significant digits, as
 * sprintf("%.7g") does here but several times faster. Return zero if the
 * magnitude is outside that range or too close to a rounding tie. */
static int seven_digits(char *text, double value)
{
    static const double power[] = {1.0, 10.0, 100.0, 1000.0, 1e4, 1e5, 1e6, 1e7};
    char digit[SIGNIFICANT];
    long whole;
    int high, low, point, i;
    if (value < 0) {
        *text++ = '-';
        value = -value;
    }
    if (value < 1 || value >= power[SIGNIFICANT])
        return 0;
    for (point = 1; value >= power[point]; ++point)
        ;
    value *= power[SIGNIFICANT - point];
    whole = (long)value;
    value -= whole;
    if (value > 0.499 && value < 0.501)
        return 0;
    if (value > 0.5 && ++whole == 10000000L)
        return 0;
    high = (int)(whole / 1000);
    low = (int)(whole - high * 1000L);
    for (i = SIGNIFICANT - 1; i >= 0; --i) {
        if (i == 3)
            low = high;
        digit[i] = '0' + low % 10;
        low /= 10;
    }
    for (i = 0; i < SIGNIFICANT; ++i) {
        if (i == point)
            *text++ = '.';
        *text++ = digit[i];
    }
    *text = 0;
    return 1;
}

void format_number(char *out, int width, double value, int style)
{
    char text[88];
    int precision = SIGNIFICANT, y, m, d;
    text[0] = 0;
    if (style == FMT_GENERAL) {
        if (!seven_digits(text, value) || strlen(text) > width)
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
    int size;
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
    size = strlen(field);
    memset(out, ' ', width);
    out[width] = 0;
    memcpy(cell.kind == LABEL ? out + 1 : out + width - size, field, size);
}
