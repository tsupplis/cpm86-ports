#include <ctype.h>
#include <string.h>
#include "names.h"

/* Patterns have two independent 8.3 fields. A trailing star fills the
 * rest of that field, and a question mark may match an unused position. */
int valid_name(const char *s, int wild)
{
    int n = 0, limit = 8, star = 0;
    for (; *s; ++s) {
        if (*s == '.' && limit == 8 && n) {
            limit = 3;
            n = star = 0;
        } else {
            /* Leading or trailing blanks alias FCB padding. Interior blanks
             * are significant and round-trip through Aztec's filename parser. */
            if (*s == ' ' && (!n || !s[1] || s[1] == '.'))
                return 0;
            if (star || ++n > limit || *s < ' ' || *s > '~' || strchr("<>.,;:=[]/\\|\"", *s))
                return 0;
            if (*s == '*' || *s == '?') {
                if (!wild)
                    return 0;
                star = *s == '*';
            }
        }
    }
    return n != 0;
}

static int match_field(const char **name, const char **pattern)
{
    const char *n = *name, *p = *pattern;
    while (*p && *p != '.') {
        if (*p == '*') {
            while (*n && *n != '.')
                ++n;
        } else {
            if (*p != '?' && *p != *n)
                return 0;
            if (*n && *n != '.')
                ++n;
        }
        ++p;
    }
    *name = n;
    *pattern = p;
    return !*n || *n == '.';
}

int name_matches(const char *name, const char *pattern)
{
    if (!match_field(&name, &pattern))
        return 0;
    if (*name)
        ++name;
    if (*pattern)
        ++pattern;
    return match_field(&name, &pattern);
}

/* Accept DISK7's B3: notation. Without a prefix, a mask applies to
 * the supplied area. A bare drive (or drive/user) is accepted by area prompts. */
int parse_spec(const char *text, Area base, Area *area, char *pattern)
{
    const char *p = text, *colon = strchr(text, ':');
    int i, user;
    *area = base;
    if (colon) {
        area->drive = toupper(*p++) - 'A';
        if (area->drive < 0 || area->drive > 15)
            return 0;
        if (p < colon) {
            user = 0;
            while (p < colon && isdigit(*p)) {
                user = user * 10 + (*p++ - '0');
                if (user > 15)
                    return 0;
            }
            area->user = user;
        }
        if (p != colon)
            return 0;
        ++p;
    }
    if (!*p)
        p = "*.*";
    if (!valid_name(p, 1))
        return 0;
    for (i = 0; p[i]; ++i)
        pattern[i] = toupper(p[i]);
    pattern[i] = 0;
    return 1;
}

/* Decode fixed-width directory fields by removing only their right padding.
 * Reject names that Aztec would fold or reinterpret when opening a file. */
int name_decode(const unsigned char *entry, char *out)
{
    int field, end, i, start = 1, n = 0;
    for (field = 0; field < 2; ++field) {
        end = field ? 12 : 9;
        while (end > start && (entry[end - 1] & 127) == ' ')
            --end;
        if (field && end > start)
            out[n++] = '.';
        for (i = start; i < end; ++i) {
            int c = entry[i] & 127;
            if (islower(c) || c == '.' || !c)
                return 0;
            out[n++] = c;
        }
        start = 9;
    }
    out[n] = 0;
    return valid_name(out, 0);
}

/* Expand one star only within its own field. The OS can then filter before
 * util.lib allocates its extent list, including for a literal-name search. */
void name_search_mask(const char *pattern, char *out)
{
    int width = 8, used = 0;
    while (*pattern) {
        if (*pattern == '*') {
            while (used < width) {
                *out++ = '?';
                ++used;
            }
        } else if (*pattern == '.') {
            *out++ = '.';
            width = 3;
            used = 0;
        } else {
            *out++ = *pattern;
            ++used;
        }
        ++pattern;
    }
    *out = 0;
}
