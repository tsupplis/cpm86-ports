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

int formula_address(const char **at, int *row, int *col)
{
    int r = 0;
    const char *s;
    s = *at;
    if (!isalpha(*s) || !isdigit(s[1]))
        return 0;
    *col = toupper(*s++) - 'A';
    while (isdigit(*s)) {
        r = r * 10 + (*s++ - '0');
        if (r > ROWS)
            return 0;
    }
    if (!r || *col < 0 || *col >= COLS)
        return 0;
    *row = r - 1;
    *at = s;
    return 1;
}

/* Translate address tokens for a copied formula, preserving constants
 * (including their exponents), function names and original spacing. */
int relocate(const char *text, char *out, int dr, int dc, int fromrow, int fromcol)
{
    const char *scan;
    const char *start;
    char addr[8];
    double value;
    int r, c, n, pad, used = 0;
    scan = text;
    while (*scan) {
        start = scan;
        if (isdigit(*scan) || *scan == '.') {
            if (!formula_decimal(&scan, &value) && scan == start)
                scan++;
        } else if (isalpha(*scan) && isdigit(scan[1]) && formula_address(&scan, &r, &c)) {
            if ((!dr || r < fromrow) && (!dc || c < fromcol)) {
                n = scan - start;
                if (used + n > TEXTLEN)
                    return 0;
                memcpy(out + used, start, n);
                used += n;
                continue;
            }
            if (r >= fromrow)
                r += dr;
            if (c >= fromcol)
                c += dc;
            if (r < 0 || r >= ROWS || c < 0 || c >= COLS)
                return 0;
            sprintf(addr, "%c%d", 'A' + c, r + 1);
            n = strlen(addr);
            if (used + n > TEXTLEN)
                return 0;
            /* Keep leading zeroes on insertion. Record sizes can then only
             * grow, so preflight of the final packed size covers every write. */
            pad = (int)(scan - start) - n;
            if (pad < 0)
                pad = 0;
            if (used + n + pad > TEXTLEN)
                return 0;
            out[used++] = addr[0];
            memset(out + used, '0', pad);
            used += pad;
            memcpy(out + used, addr + 1, n - 1);
            used += n - 1;
            continue;
        } else if (isalpha(*scan)) {
            /* Digits in function names such as LOG10 are part of the name. */
            while (isalnum(*scan))
                scan++;
        } else
            scan++;
        n = scan - start;
        if (used + n > TEXTLEN)
            return 0;
        memcpy(out + used, start, n);
        used += n;
    }
    out[used] = 0;
    return 1;
}
