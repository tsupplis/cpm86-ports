/* NDX stores numbers and Julian day numbers as little-endian binary64.
 * Work directly on decimal digits to round once, independently of the
 * target's floating-point library and of the presence of an 8087. */
#include <stdio.h>
#include <string.h>
#include "field.h"
#include "ndxkey.h"

typedef unsigned char byte;

/* Repeated division produces integer bits least significant first.
 * A 20-digit DBF integer needs at most 67 bits. */
static int whole_bits(byte *digits, int n, byte *bits)
{
    int first = 0, count = 0, carry, i, v;
    while (first < n && !digits[first]) ++first;
    while (first < n) {
        carry = 0;
        for (i = first; i < n; ++i) {
            v = carry * 10 + digits[i];
            digits[i] = v / 2;
            carry = v % 2;
        }
        bits[count++] = carry;
        if (!digits[first]) ++first;
    }
    return count;
}

/* Doubling a decimal fraction yields its next binary digit as the carry. */
static int fraction_bit(byte *digits, int n)
{
    int carry = 0, v;
    while (n) {
        --n;
        v = 2 * digits[n] + carry;
        digits[n] = v % 10;
        carry = v / 10;
    }
    return carry;
}

static void binary64(const char *text, byte *key)
{
    byte digits[20], bits[67];
    int negative = *text == '-', n = 0, whole, count, exponent;
    int i, bit, sticky = 0;
    memset(key, 0, 8);
    if (negative) ++text;
    while (*text && *text != '.') digits[n++] = *text++ - '0';
    whole = n;
    count = whole_bits(digits, whole, bits);
    if (*text) ++text;
    n = 0;
    while (*text) digits[n++] = *text++ - '0';
    if (count) {
        exponent = --count;
    } else {
        for (i = 0; i < n && !digits[i]; ++i) {}
        if (i == n) return;
        exponent = -1;
        while (!fraction_bit(digits, n)) --exponent;
    }

    /* The leading one is implicit. DBF widths keep every nonzero value
     * within the normal exponent range. Save one extra bit for rounding. */
    exponent += 1023;
    key[7] = (negative ? 128 : 0) | (exponent >> 4);
    key[6] = (exponent & 15) << 4;
    for (i = 51; i >= -1; --i) {
        bit = count ? bits[--count] : fraction_bit(digits, n);
        if (i >= 0 && bit) key[i / 8] |= 1 << (i % 8);
    }
    if (!bit) return;
    while (count) sticky |= bits[--count];
    for (i = 0; i < n; ++i) sticky |= digits[i];
    if (sticky || (key[0] & 1)) {
        /* Round to nearest, ties to even. Carry into the exponent is valid. */
        for (i = 0; i < 8; ++i)
            if (++key[i]) break;
    }
}

/* March starts the computational year, moving leap day to its end.
 * The constant anchors Gregorian 2000-01-01 at Julian day 2451545. */
static long julian(const char *date)
{
    int year = 0, month, day, i;
    for (i = 0; i < 4; ++i) year = year * 10 + date[i] - '0';
    month = 10 * (date[4] - '0') + date[5] - '0';
    day = 10 * (date[6] - '0') + date[7] - '0';
    if (month < 3) {
        --year;
        month += 12;
    }
    return 1721119L + 365L * year + year / 4 - year / 100 + year / 400
         + (153 * (month - 3) + 2) / 5 + day;
}

int key_literal(const dbf_field_t *f, const char *text, char *key, char *canonical)
{
    char day[12];
    if (!field_value(f, text, canonical)) return DBF_RANGE;
    if (f->type == 'C') {
        memset(key, ' ', f->width);
        memcpy(key, canonical, strlen(canonical));
    } else if (f->type == 'D' && *canonical) {
        sprintf(day, "%ld", julian(canonical));
        binary64(day, (byte *)key);
    } else {
        binary64(canonical, (byte *)key);
    }
    return DBF_OK;
}

int key_record(dbf_t *db, int field, char *key, char *canonical)
{
    const dbf_field_t *f = dbf_field(db, field);
    char raw[101], *start = raw;
    int n, rc = field_read(db, field, raw, sizeof(raw));
    if (rc) return rc;
    n = f->width;
    while (n && raw[n - 1] == ' ') raw[--n] = 0;
    if (f->type == 'N') while (*start == ' ') ++start;
    return key_literal(f, start, key, canonical) ? DBF_FORMAT : DBF_OK;
}
