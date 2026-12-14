/* DBF storage and command literals meet here. Keep all comparisons at
 * the declared scale and width, independent of host floating point. */
#include <string.h>
#include "field.h"
#include "syntax.h"

/* Normalise decimal strings without converting through a binary number.
 * This preserves all twenty digits available in a DBF numeric field. */
static int decimal(const dbf_field_t *f, const char *s, char *out)
{
    const char *whole, *frac;
    int digits, places, neg = (*s == '-'), i, nonzero = 0;
    if (*s == '-' || *s == '+') ++s;
    if (!ascii_digit(*s)) return 0;
    while (*s == '0' && ascii_digit(s[1])) ++s;
    whole = s;
    while (ascii_digit(*s)) { if (*s++ != '0') nonzero = 1; }
    digits = s - whole;
    if (*s == '.') ++s;
    frac = s;
    while (ascii_digit(*s)) { if (*s++ != '0') nonzero = 1; }
    places = s - frac;
    if (*s || places > f->decimals) return 0;
    neg = neg && nonzero;
    if (digits + neg + (f->decimals ? 1 + f->decimals : 0) > f->width) return 0;
    if (neg) *out++ = '-';
    memcpy(out, whole, digits);
    out += digits;
    if (f->decimals) *out++ = '.';
    for (i = 0; i < f->decimals; ++i) *out++ = i < places ? frac[i] : '0';
    *out = 0;
    return 1;
}

static int date_ok(const char *s)
{
    static const char days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    int i, month, day, year = 0;
    if (strlen(s) != 8) return 0;
    for (i = 0; i < 8; ++i) if (!ascii_digit(s[i])) return 0;
    for (i = 0; i < 4; ++i) year = year * 10 + s[i] - '0';
    month = (s[4]-'0') * 10 + s[5]-'0';
    day = (s[6]-'0') * 10 + s[7]-'0';
    if (!year || month < 1 || month > 12 || day < 1) return 0;
    return day <= days[month-1] ||
        (month == 2 && day == 29 && year % 4 == 0 &&
         (year % 100 != 0 || year % 400 == 0));
}

int field_read(dbf_t *db, int field, char *out, int capacity)
{
    int i, width, rc = dbf_get(db, field, out, capacity);
    if (rc) return rc;
    width = dbf_field(db, field)->width;
    for (i = strlen(out); i < width; ++i) {
        if (out[i] && out[i] != ' ') return DBF_FORMAT;
        out[i] = ' ';
    }
    return DBF_OK;
}

int field_value(const dbf_field_t *f, const char *text, char *out)
{
    char c;
    int n = strlen(text);
    if (!n) { *out = 0; return 1; }
    if (f->type == 'N') return decimal(f, text, out);
    if (n > f->width) return 0;
    if (f->type == 'L') {
        c = ascii_upper(*text);
        if (!strchr("TFYN?", c)) return 0;
        out[0] = c == 'Y' ? 'T' : c == 'N' ? 'F' : c;
        out[1] = 0;
    } else {
        if (f->type == 'D' && !date_ok(text)) return 0;
        while (n && text[n-1] == ' ') --n;
        memcpy(out, text, n);
        out[n] = 0;
    }
    return 1;
}
