/* CP/M-86 last-record byte counts. The BDOS calls use the same drive
 * and user area as Aztec's filename parser. Restore the caller's user
 * area on every exit. A count of zero denotes a full final record. */
#include <cpm.h>
#include <string.h>
#include "fsave.h"
#include "fsplat.h"

extern unsigned bdosver(void);

/* Interpret the BDOS version as a family and a release level together.
 * The same release number can use different last-record conventions. */
int fs_exact(void)
{
    unsigned version = bdosver();
    unsigned family = version >> 8;
    unsigned level = version & 255;
    return (family == 0 && level >= 0x30) ||
           ((family == 0x14 || family == 0x16) && level >= 0x31) ||
           (family == 0x10 && level == 0x41);
}

static int fileLength(const char *name, long *length, int writing)
{
    unsigned char fcb[36];
    int olduser, user, ok = 0;
    unsigned count;
    long records;

    if (!fs_exact()) {
        *length = -1;
        return 1;
    }
    memset(fcb, 0, sizeof(fcb));
    user = fcbinit((char *)name, fcb);
    if (user < 0)
        return 0;
    olduser = bdos(32, 255) & 255;
    bdos(32, user);
    /* Setting the current-record field to FFh asks Open (15) to return
     * the last-record byte count there. Reset it before Close (16). */
    fcb[32] = 255;
    if ((bdos(15, (int)fcb) & 255) != 255) {
        count = fcb[32];
        fcb[32] = 0;
        if ((bdos(16, (int)fcb) & 255) != 255) {
            if (writing) {
                /* Attribute F6 selects a last-record byte-count update
                 * for Set File Attributes (30). Zero means a full record. */
                fcb[6] |= 0x80;
                fcb[32] = (unsigned)*length & 127;
                ok = (bdos(30, (int)fcb) & 255) != 255;
            } else if (count <= 128 && (bdos(35, (int)fcb) & 255) != 255) {
                /* Compute File Size (35) returns the number of records in
                 * the three little-endian random-record bytes. */
                records = fcb[33] + 256L * fcb[34] + 65536L * fcb[35];
                *length = records * 128L;
                if (records && count)
                    *length -= 128 - count;
                ok = 1;
            }
        }
    }
    bdos(32, olduser);
    return ok;
}

int fs_length(const char *name, long *length) { return fileLength(name, length, 0); }

int fs_setlength(const char *name, long length)
{
    return !(length & 127) || fileLength(name, &length, 1);
}

/* Aztec accepts [user/][drive:]name. A slash elsewhere is not a path
 * separator. Check the user range before Aztec packs it into one byte. */
int fs_valid(const char *name)
{
    unsigned char fcb[36];
    const char *slash, *p;
    int user = 0;

    if (!*name || strlen(name) >= FS_NAME || strpbrk(name, "*?\""))
        return 0;
    slash = strchr(name, '/');
    if (!slash)
        return 1;
    for (p = name; *p >= '0' && *p <= '9'; ++p) {
        user = user * 10 + (*p - '0');
        if (user > 15)
            return 0;
    }
    if (p == name || p != slash || !slash[1] || strchr(slash + 1, '/'))
        return 0;
    return fcbinit((char *)name, fcb) == user && fcb[1] != ' ';
}

/* Use the runtime's 8.3 identity, including its extension truncation. */
int fs_same(const char *a, const char *b)
{
    unsigned char first[36], second[36];
    int user = fcbinit((char *)a, first);
    return user >= 0 && user == fcbinit((char *)b, second) &&
           !memcmp(first, second, 12); /* drive, basename, extension */
}

/* The CP/M runtime refuses to rename over an existing directory entry. */
int fs_move(const char *from, const char *to)
{
    return rename(from, to);
}
