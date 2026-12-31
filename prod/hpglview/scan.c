/* Stream HP-GL/2 without a line or command length limit. A CP/M text
 * file can end in control-Z followed by arbitrary record padding. */
#include <string.h>
#include "scan.h"

static void read_byte(scan_t *s)
{
    if (!--s->left) {
        s->left = 128;
        if (s->cancel()) {
            s->error = "Cancelled";
            s->ch = EOF;
            return;
        }
    }
    s->ch = getc(s->file);
    if (s->ch == EOF && ferror(s->file)) s->error = "Plot read error";
}

static void advance(scan_t *s)
{
    read_byte(s);
    if (s->ch == 26) s->ch = EOF;
}

/* PE ignores control characters, including CP/M's text EOF marker.
 * Return to text lookahead immediately after its mandatory semicolon. */
int scan_pe_byte(scan_t *s)
{
    int c;

    do {
        c = s->ch;
        if (c == EOF) {
            if (!s->error) s->error = "Unterminated PE";
            return EOF;
        }
        if ((c & 127) == ';') {
            advance(s);
            return ';';
        }
        read_byte(s);
    } while ((c & 127) <= 32 || (c & 127) == 127);
    return c;
}

void scan_start(scan_t *s, FILE *file, int (*cancel)(void))
{
    s->file = file;
    s->cancel = cancel;
    s->left = 1;
    s->terminator = 3;
    s->print_end = 0;
    s->error = NULL;
    advance(s);
}

static int letter(int c)
{
    if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    return c >= 'A' && c <= 'Z' ? c : 0;
}

static void spaces(scan_t *s)
{
    while (s->ch == 0 || s->ch == ' ' || s->ch == '\t' || s->ch == '\r' || s->ch == '\n')
        advance(s);
}

int scan_command(scan_t *s, char *name)
{
    int i;

    spaces(s);
    while (s->ch == ';') {
        advance(s);
        spaces(s);
    }
    if (s->ch == EOF) return 0;
    for (i = 0; i < 2; ++i) {
        name[i] = letter(s->ch);
        if (!name[i]) {
            if (!s->error) s->error = "Expected HP-GL command";
            return 0;
        }
        /* Even the first PE byte may be control-Z. */
        if (i && name[0] == 'P' && name[1] == 'E') read_byte(s);
        else advance(s);
    }
    name[2] = 0;
    return !s->error;
}

/* Largest whole part of a plot number. */
#define LIMIT 1073741824L

/* Return zero at a command boundary. Distinguish invalid numbers from
 * absent optional parameters through s->error. Collect the whole part in
 * a long, because the target multiplies floating-point values in software. */
int scan_number(scan_t *s, double *value)
{
    int negative, digit, digits = 0;
    long whole = 0;
    double n, place = 0.1;

    spaces(s);
    if (s->ch == EOF || s->ch == ';' || letter(s->ch)) return 0;
    if (s->ch == ',') {
        advance(s);
        spaces(s);
    }
    negative = s->ch == '-';
    if (negative || s->ch == '+') advance(s);
    while (s->ch >= '0' && s->ch <= '9') {
        digit = s->ch - '0';
        if (whole > LIMIT / 10 || (whole == LIMIT / 10 && digit > LIMIT % 10)) {
            s->error = "Plot number out of range";
            return 0;
        }
        whole = whole * 10 + digit;
        digits = 1;
        advance(s);
    }
    n = whole;
    if (s->ch == '.') {
        advance(s);
        while (s->ch >= '0' && s->ch <= '9') {
            if (place >= 1e-10) {
                n += (s->ch - '0') * place;
                place *= 0.1;
            }
            digits = 1;
            advance(s);
        }
    }
    if (!digits && !s->error) s->error = "Expected plot number";
    *value = negative ? -n : n;
    return digits && !s->error;
}

/* DT treats the very first byte as data, even a space. */
const char *scan_dt(scan_t *s)
{
    double mode = 1;

    s->terminator = 3;
    s->print_end = 0;
    if (s->ch == ';' || s->ch == EOF) return NULL;
    s->terminator = s->ch;
    advance(s);
    if (scan_number(s, &mode)) {
        if (mode != 0 && mode != 1) return "Invalid DT mode";
        s->print_end = mode == 0;
    }
    return s->error;
}

/* LO needs the extent before the first stroke. Buffer only this label,
 * retaining embedded semicolons and command-like text. */
const char *scan_label(scan_t *s, char *buf, int size)
{
    int n = 0, c;

    while (s->ch != EOF) {
        c = s->ch;
        advance(s);
        if (c != s->terminator || s->print_end) {
            if (n >= size - 1) return "Label too long";
            buf[n++] = c ? c : ' ';
        }
        if (c == s->terminator) {
            buf[n] = 0;
            return s->error;
        }
    }
    return s->error ? s->error : "Unterminated label";
}

void scan_skip(scan_t *s, const char *name)
{
    int end = ';';

    if (!strcmp(name, "CO")) {
        spaces(s);
        if (s->ch == '"') {
            advance(s);
            end = '"';
        }
    }
    while (s->ch != EOF && s->ch != end) advance(s);
    if (s->ch != EOF) advance(s);
}
