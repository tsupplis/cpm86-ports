/* In-place tokenisation, command numbers and schema declarations. */
#include <string.h>
#include "syntax.h"

static int space(char c) { return c == ' ' || c == '\t'; }
int ascii_digit(char c) { return c >= '0' && c <= '9'; }
char ascii_upper(char c) { return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c; }
static int letter(char c) { return ascii_upper(c) >= 'A' && ascii_upper(c) <= 'Z'; }

void begin_line(input_t *in, char *line)
{
    in->next = line;
    in->bad = 0;
}

char *word(input_t *in)
{
    char *p = in->next, *start;
    char quote;
    while (space(*p)) ++p;
    in->next = p;
    if (!*p || in->bad) return NULL;
    if (*p == '"' || *p == '\'') {
        quote = *p++;
        start = p;
        while (*p && *p != quote) ++p;
        if (!*p || (p[1] && !space(p[1]))) {
            in->bad = 1;
            return NULL;
        }
    } else {
        start = p;
        while (*p && !space(*p)) ++p;
    }
    if (*p) *p++ = 0;
    in->next = p;
    return start;
}

int end_of_line(input_t *in)
{
    while (space(*in->next)) ++in->next;
    return !in->bad && !*in->next;
}

int equal_word(const char *a, const char *b)
{
    if (!a || !b) return 0;
    while (*a && ascii_upper(*a) == ascii_upper(*b)) { ++a; ++b; }
    return ascii_upper(*a) == ascii_upper(*b);
}

/* Bound the magnitude before multiplying on the target's signed long. */
int integer(const char *s, long *number)
{
    long n = 0;
    int sign;
    if (!s) return 0;
    sign = *s == '-' ? -1 : 1;
    if (*s == '+' || *s == '-') ++s;
    if (!ascii_digit(*s)) return 0;
    while (ascii_digit(*s)) {
        int d = *s++ - '0';
        if (n > (2147483647L - d) / 10) return 0;
        n = n * 10 + d;
    }
    *number = sign < 0 ? -n : n;
    return !*s;
}

int field_spec(input_t *in, const char *name, dbf_field_t *f)
{
    char *type, *arg;
    int i;
    long width, scale = 0;
    if (!name || !letter(*name) || strlen(name) > 10) return 0;
    memset(f, 0, sizeof(*f));
    for (i = 0; name[i]; ++i) {
        if (!letter(name[i]) && !ascii_digit(name[i]) && name[i] != '_') return 0;
        f->name[i] = ascii_upper(name[i]);
    }
    type = word(in);
    if (!type || strlen(type) != 1) return 0;
    f->type = ascii_upper(*type);
    switch (f->type) {
    case 'D': width = 8; break;
    case 'L': width = 1; break;
    case 'C':
    case 'N':
        if (!integer(word(in), &width) || width < 1 || width > 254) return 0;
        if (f->type == 'N') {
            arg = word(in);
            if (arg && !integer(arg, &scale)) return 0;
            if (width > 20 || scale < 0 || (scale && scale > width - 2)) return 0;
        }
        break;
    default: return 0;
    }
    f->width = (unsigned char)width;
    f->decimals = (unsigned char)scale;
    return end_of_line(in);
}

/* Apply a declaration only after the replacement fits the whole schema.
 * The record width includes the DBF deletion marker. */
const char *schema_set(schema_t *s, int row, char *line)
{
    input_t in;
    dbf_field_t f;
    char *name;
    int i, width = s->width;
    begin_line(&in, line);
    name = word(&in);
    if (!field_spec(&in, name, &f)) return "? Invalid field declaration";
    for (i = 0; i < s->count; ++i)
        if (i != row && equal_word(s->fields[i].name, f.name))
            return "? Duplicate field";
    if (row < s->count) width -= s->fields[row].width;
    if (row >= SCHEMA_MAX || width + f.width > 4000) return "? DBF limit exceeded";
    s->fields[row] = f;
    if (row == s->count) ++s->count;
    s->width = width + f.width;
    return NULL;
}
