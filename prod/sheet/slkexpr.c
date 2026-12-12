/* Translate SHEET addresses to SYLK R1C1. Resolve relative SYLK
 * coordinates at the formula's own cell on import. */
#include <ctype.h>
#include <string.h>
#include "sheet.h"
#include "funcs.h"
#include "formula.h"

static int append(char **out, unsigned *room, const char *text)
{
    unsigned n = strlen(text);
    if (n >= *room)
        return 0;
    memcpy(*out, text, n);
    *out += n;
    **out = 0;
    *room -= n;
    return 1;
}

static int digits(const char **at, int *n)
{
    const char *s = *at;
    *n = 0;
    if (!isdigit(*s))
        return 0;
    while (isdigit(*s)) {
        *n = *n * 10 + (*s++ - '0');
        if (*n > ROWS)
            return 0;
    }
    *at = s;
    return 1;
}

static int component(const char **at, int origin, int limit, int *result)
{
    const char *s = *at;
    int n = origin, sign = 1;
    if (*s == '[') {
        ++s;
        if (*s == '-') {
            ++s;
            sign = -1;
        } else if (*s == '+')
            ++s;
        if (!digits(&s, &n) || *s++ != ']')
            return 0;
        n = origin + sign * n;
    } else if (isdigit(*s) && !digits(&s, &n))
        return 0;
    if (n < 1 || n > limit)
        return 0;
    *result = n;
    *at = s;
    return 1;
}

static int ref(const char **at, char *out, int exporting, int row, int col)
{
    const char *s = *at;
    int r, c;
    if (exporting) {
        c = toupper(*s++) - 'A' + 1;
        if (c < 1 || c > COLS || !digits(&s, &r) || r < 1)
            return 0;
        sprintf(out, "R%dC%d", r, c);
    } else {
        if (toupper(*s++) != 'R' || !component(&s, row + 1, ROWS, &r))
            return 0;
        if (toupper(*s++) != 'C' || !component(&s, col + 1, COLS, &c))
            return 0;
        sprintf(out, "%c%d", 'A' + c - 1, r);
    }
    *at = s;
    return 1;
}

/* Recognize the exact parenthesized power produced for SQR on export.
 * Recover it before expanding into the 70-character worksheet buffer. */
static int square_group(const char *s)
{
    int depth = 1;
    if (s[0] != '(' || s[1] != '(')
        return 0;
    s += 2;
    while (*s && depth) {
        if (*s == '(')
            depth++;
        if (*s == ')')
            depth--;
        s++;
    }
    return depth == 0 && !strncmp(s, "^2)", 3);
}

/* One byte per open group. A range argument keeps its colon in SYLK.
 * The two square forms account for the extra parentheses around x^2. */
enum GroupKind { PLAIN_GROUP, EXPORT_SQUARE, RANGE_ARGUMENTS, IMPORT_SQUARE };

/* Return false if the formula cannot be represented in the destination
 * buffer or uses tokens outside SHEET's arithmetic dialect. */
int convert_expr(const char *s, char *out, unsigned room, int exporting, int row, int col)
{
    char word[12], first[12], last[12], token[40], endings[TEXTLEN + 1];
    const char *p;
    const Function *function;
    int n, depth = 0, square;
    if (!room)
        return 0;
    *out = 0;
    while (*s) {
        if (!exporting && square_group(s)) {
            if (depth >= TEXTLEN || !append(&out, &room, "SQR("))
                return 0;
            endings[depth++] = IMPORT_SQUARE;
            s += 2;
            continue;
        }
        if (*s == ' ') {
            if (!exporting && !append(&out, &room, " "))
                return 0;
            ++s;
            continue;
        }
        if (isdigit(*s) || *s == '.') {
            p = s;
            while (isdigit(*s))
                ++s;
            if (*s == '.') {
                ++s;
                while (isdigit(*s))
                    ++s;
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
            n = s - p;
            if ((unsigned)n >= room)
                return 0;
            memcpy(out, p, n);
            out += n;
            *out = 0;
            room -= n;
            continue;
        }
        if (*s == '@' && exporting && isalpha(s[1]))
            ++s;
        if (isalpha(*s)) {
            p = s;
            if (ref(&p, first, exporting, row, col)) {
                s = p;
                while (exporting && *s == ' ')
                    ++s;
                p = s;
                if (exporting && (*s == '~' || formula_range(&p))) {
                    int scalar = *s == '~' || !depth || endings[depth - 1] != RANGE_ARGUMENTS;
                    s = *s == '~' ? s + 1 : p;
                    while (*s == ' ')
                        ++s;
                    if (!ref(&s, last, 1, row, col))
                        return 0;
                    sprintf(token, scalar ? "SUM(%s:%s)" : "%s:%s", first, last);
                } else
                    strcpy(token, first);
            } else {
                n = 0;
                while (isalnum(*s) && n < 10)
                    word[n++] = toupper(*s++);
                word[n] = 0;
                while (*s == ' ')
                    ++s;
                function = function_named(word);
                if (!function)
                    return 0;
                if (function->form == FN_CONSTANT) {
                    if (*s == '(') {
                        ++s;
                        while (*s == ' ')
                            ++s;
                        if (*s++ != ')')
                            return 0;
                    }
                    if (!append(&out, &room, function->name) ||
                        (exporting && !append(&out, &room, "()")))
                        return 0;
                    continue;
                }
                if (*s != '(' || depth >= TEXTLEN)
                    return 0;
                ++s;
                /* Restore a range sum to its compact SHEET spelling. */
                if (!exporting && !strcmp(word, "SUM")) {
                    p = s;
                    if (ref(&p, first, 0, row, col) && *p++ == ':' &&
                        ref(&p, last, 0, row, col) && *p == ')') {
                        /* Inside a list the sum is one scalar argument.
                         * Keep the compact spelling for 70-byte legacy formulas. */
                        sprintf(token, "%s%c%s", first,
                                depth && endings[depth - 1] == RANGE_ARGUMENTS ? '~' : ':',
                                last);
                        if (!append(&out, &room, token))
                            return 0;
                        s = p + 1;
                        continue;
                    }
                }
                square = exporting && function->id == F_SQR;
                if (square)
                    strcpy(token, "((");
                else
                    sprintf(token, "%s(",
                            function->id == F_AVG && !exporting ? "AVG" : function->name);
                if (square)
                    endings[depth++] = EXPORT_SQUARE;
                else if (function->form == FN_LIST || function->form == FN_SERIES ||
                         function->form == FN_RANGES || function->form == FN_CHOICE)
                    endings[depth++] = RANGE_ARGUMENTS;
                else
                    endings[depth++] = PLAIN_GROUP;
            }
        } else {
            if (!strchr("()+-*/^:,<>=", *s))
                return 0;
            token[0] = *s++;
            token[1] = 0;
            if (token[0] == '(') {
                if (depth >= TEXTLEN)
                    return 0;
                endings[depth++] = PLAIN_GROUP;
            } else if (token[0] == ')') {
                if (!depth)
                    return 0;
                --depth;
                if (endings[depth] == EXPORT_SQUARE)
                    strcpy(token, ")^2)");
                if (endings[depth] == IMPORT_SQUARE)
                    s += 3;
            }
        }
        if (!append(&out, &room, token))
            return 0;
    }
    return depth == 0;
}
