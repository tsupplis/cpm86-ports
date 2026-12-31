#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "sheet.h"
#include "formula.h"

int formula_decimal(const char **at, double *value)
{
    static const double power[] = {1.0, 10.0, 100.0, 1000.0, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9};
    const char *s = *at, *first = s;
    int digits = 0, fraction = 0;
    long whole = 0;
    for (;; ++s) {
        if (*s == '.' && !fraction)
            fraction = digits + 1;
        else if (isdigit(*s)) {
            if (++digits <= 9)
                whole = whole * 10 + (*s - '0');
        } else
            break;
    }
    if (!digits)
        return 0;
    /* Up to nine digits, one exact quotient replaces the decimal conversion. */
    if (digits <= 9 && toupper(*s) != 'E') {
        *value = whole;
        if (fraction && fraction <= digits)
            *value /= power[digits - fraction + 1];
        *at = s;
        return 1;
    }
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
    if (isalpha(*s)) {
        if (c != 0)
            return 0;
        c = 26 + toupper(*s++) - 'A';
    }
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

int formula_column(char *out, int col)
{
    int n = 0;
    if (col >= 26) {
        out[n++] = 'A';
        col -= 26;
    }
    out[n++] = 'A' + col;
    out[n] = 0;
    return n;
}

/* Preserve the row's digit width independently of the column letters.
 * A move across Z/AA must not add or remove a leading zero. */
void formula_write_padded(char *out, int row, int col, int fixed, int digits)
{
    int n;
    if (fixed & FIX_COL)
        *out++ = '$';
    out += formula_column(out, col);
    if (fixed & FIX_ROW)
        *out++ = '$';
    ++row;
    n = row > 99 ? 3 : row > 9 ? 2 : 1;
    if (n < digits)
        n = digits;
    out[n] = 0;
    while (n--) {
        out[n] = '0' + row % 10;
        row /= 10;
    }
}

void formula_write_address(char *out, int row, int col, int fixed)
{
    formula_write_padded(out, row, col, fixed, 0);
}
