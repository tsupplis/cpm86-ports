/* CP/M-86 last-record byte counts. The BDOS calls use the same drive
 * and user area as Aztec's filename parser. Restore the caller's user
 * area on every exit. A count of zero denotes a full final record. */
#include <cpm.h>
#include <string.h>
#include "fsave.h"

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
