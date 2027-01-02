/* CP/M-86 file names as typed: [user/][drive:]name[.type] */
#include "filename.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <cpm.h>
#include "util.h"

/* Validate before fcbinit can truncate a component or expand a wildcard.
 * Aztec accepts a decimal user area followed by '/' before the drive. */
int fs_valid_name(const char *name)
{
    const char *p = name, *slash = strchr(name, '/');
    unsigned user = 0;
    int base = 0, ext = 0, dot = 0;
    if (slash) {
        if (p == slash)
            return 0;
        while (p < slash) {
            if (!isdigit(*p))
                return 0;
            user = user * 10 + (*p++ - '0');
            if (user >= 255)
                return 0;
        }
        ++p;
    }
    if (*p && p[1] == ':') {
        if (toupper(*p) < 'A' || toupper(*p) > 'P')
            return 0;
        p += 2;
    }
    for (; *p; ++p) {
        if (*p == '.') {
            if (dot)
                return 0;
            dot = 1;
        } else {
            if ((unsigned char)*p <= ' ' || (unsigned char)*p >= 127 ||
                strchr("<>,;:=?*[]/\\|", *p))
                return 0;
            if (dot)
                ++ext;
            else
                ++base;
            if (base > 8 || ext > 3)
                return 0;
        }
    }
    return base != 0;
}

/* Compare the concrete drive, user and 8.3 identity. fcbinit represents
 * an omitted user by 255 even when the explicit user is the current one. */
int fs_same(const char *a, const char *b)
{
    unsigned char first[36], second[36];
    int ua = fcbinit((char *)a, first), ub = fcbinit((char *)b, second);
    if (ua < 0 || ub < 0)
        return 0;
    if (ua != ub) {
        if (ua == 255)
            ua = getusr();
        if (ub == 255)
            ub = getusr();
        if (ua != ub)
            return 0;
    }
    if (!first[0])
        first[0] = 1 + getcurdrv();
    if (!second[0])
        second[0] = 1 + getcurdrv();
    return !memcmp(first, second, 12);
}
