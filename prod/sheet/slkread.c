#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include "sheet.h"
#include "sylk.h"
#include "overlay.h"

static int coordinate(char *s, int limit)
{
    int n = 0;
    if (!isdigit(*s))
        return -1;
    while (isdigit(*s)) {
        n = n * 10 + (*s++ - '0');
        if (n > limit)
            return -1;
    }
    return *s ? -1 : n - 1;
}

/* Compact doubled field separators before interpreting the field. */
static char *field(char **next)
{
    char *start = *next, *src = start, *dst = start;
    while (*src) {
        if (*src == ';') {
            src++;
            if (*src != ';')
                break;
        }
        *dst++ = *src++;
    }
    *dst = 0;
    *next = src;
    return start;
}

static int record(char *line, int *row, int *col, int mode)
{
    char *item, *val = NULL, *expr = NULL, *p;
    int n = 0;
    Cell c;
    memset(&c, 0, sizeof(c));
    while (*line) {
        item = field(&line);
        switch (*item) {
        case 'X':
            *col = coordinate(item + 1, COLS);
            break;
        case 'Y':
            *row = coordinate(item + 1, ROWS);
            break;
        case 'K':
            val = item + 1;
            break;
        case 'E':
            expr = item + 1;
            break;
        default:
            return 0;
        }
    }
    if (*row < 0 || *col < 0)
        return 0;
    if (expr) {
        c.kind = FORMULA;
        if (!convert_expr(expr, c.text, sizeof(c.text), mode, *row, *col))
            return 0;
    } else if (val && *val == '"') {
        c.kind = LABEL;
        for (p = val + 1; *p; p++) {
            if (*p == '"') {
                if (!p[1])
                    break;
                if (*++p != '"')
                    return 0;
            }
            if (n == TEXTLEN)
                return 0;
            c.text[n++] = *p;
        }
        if (*p != '"')
            return 0;
    } else if (val && strlen(val) <= TEXTLEN && number(val, &c.value)) {
        c.kind = NUMBER;
        strcpy(c.text, val);
    } else
        return !val;
    return cell_put(*row, *col, &c);
}

/* Ignore optional geometry outside the supported range, including numbers
 * too large for the target int. It must never prevent recovery of cells. */
static int layout_numbers(const char *s, int *values, int count)
{
    int i, n;
    for (i = 0; i < count; ++i) {
        if (i && *s != ' ')
            return 0;
        while (*s == ' ')
            ++s;
        if (!isdigit(*s))
            return 0;
        n = 0;
        while (isdigit(*s)) {
            if (n > 999)
                return 0;
            n = n * 10 + (*s++ - '0');
        }
        values[i] = n;
    }
    return !*s;
}

/* Only interpret the number formats the painter supports. Other formats
 * can still carry X/Y coordinates for the following cell record. */
static int read_style(const char *s)
{
    if (strlen(s) != 3 || !strchr("CDGLRX-", s[2]) || s[1] < '0' || s[1] > '6')
        return FMT_INHERIT;
    if (*s == 'F')
        return FMT_FIXED + s[1] - '0';
    if (*s == '%')
        return FMT_PERCENT + s[1] - '0';
    return *s == 'G' ? FMT_GENERAL : FMT_INHERIT;
}

/* F and C share a current cell. Width ranges do not move it. Keep an
 * invalid coordinate invalid until replaced, so an implicit C cannot
 * accidentally write to the previous cell. */
static void read_format(char *line, SheetLayout *layout, NumberFormats *formats, int *row, int *col)
{
    int v[3], i, style = FMT_INHERIT, date = 0, column = -1, cell = 0;
    char *item;
    while (*line) {
        item = field(&line);
        if (*item == 'X') {
            *col = coordinate(item + 1, COLS);
            cell = 1;
        } else if (*item == 'Y') {
            *row = coordinate(item + 1, ROWS);
            cell = 1;
        } else if (*item == 'C')
            column = coordinate(item + 1, COLS);
        else if (*item == 'F')
            style = read_style(item + 1);
        else if (!strcmp(item, "ZDATE1979"))
            date = 1;
        else if (*item == 'W' && layout_numbers(item + 1, v, 3) && v[0] >= 1 &&
                 v[2] >= MIN_WIDTH && v[2] <= MAX_WIDTH) {
            for (i = v[0]; i <= v[1] && i <= COLS; ++i)
                layout->width[i - 1] = v[2];
        }
    }
    if (date)
        style = FMT_DATE;
    if (style) {
        if (column >= 0)
            formats->column[column] = style;
        else if (cell && *row >= 0 && *col >= 0)
            formats->cell[*row][*col] = style;
    }
}

static const char *read_sylk(ReadRequest *request)
{
    FILE *f = request->file;
    NumberFormats *formats = request->formats;
    SheetLayout *layout = request->layout;
    char line[600];
    int header = 0, done = 0, row = 0, col = 0, mode = SYLK_READ;
    int freeze[2];
    layout_defaults(layout);
    while (sheet_line(line, sizeof(line), f)) {
        if (!header) {
            char *fields = line + 3;
            if (strncmp(line, "ID;", 3))
                break;
            /* Old Sheet saved every coordinate as RnCn, including references
             * that moved on copy. Only its exact producer ID uses that rule. */
            if (!strcmp(field(&fields), "PSHEET"))
                mode = SYLK_READ_LEGACY;
            while (*fields) {
                char *item = field(&fields);
                if (!strncmp(item, "ZFREEZE ", 8) && layout_numbers(item + 8, freeze, 2) &&
                    freeze[0] < ROWS && freeze[1] < COLS) {
                    layout->frozen_rows = freeze[0];
                    layout->frozen_cols = freeze[1];
                }
            }
            header = 1;
        } else if (!strcmp(line, "E")) {
            done = 1;
            break;
        } else if (!strncmp(line, "C;", 2)) {
            if (!record(line + 2, &row, &col, mode))
                break;
        } else if (!strncmp(line, "F;", 2)) {
            read_format(line + 2, layout, formats, &row, &col);
        } else if (strncmp(line, "B;", 2) && strncmp(line, "P;", 2))
            break;
    }
    return done && !ferror(f) ? NULL : "Invalid or unsupported SYLK worksheet";
}

/* Both directions use the same expression translator in this overlay. */
const char *ovmain(int op, void *request)
{
    if (op == WRITE_SYLK)
        return write_sylk(request);
    return read_sylk(request);
}
