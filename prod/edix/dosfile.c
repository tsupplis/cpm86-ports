/* DOS 1.x uses drive-qualified 8.3 names and stores lengths in bytes. */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <regs.h>
#include "fsave.h"
#include "fsplat.h"

static unsigned char upper(unsigned char c)
{
    return c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c;
}

/* Construct the drive/name/extension fields used by FCB rename. Reject
 * truncation, wildcards, path syntax and DOS devices before opening a file. */
static int fileKey(const char *name, unsigned char *key)
{
    unsigned char c;
    int pos = 1, limit = 9;
    memset(key, ' ', 12);
    key[0] = 0;
    if (*name && name[1] == ':') {
        c = upper(*name);
        if (c < 'A' || c > 'Z')
            return 0;
        key[0] = c - 'A' + 1;
        name += 2;
    }
    while ((c = *name++) != 0) {
        if (c == '.' && limit == 9 && pos > 1) {
            pos = 9;
            limit = 12;
        } else {
            /* DOS 1.x strips bit 7 when parsing names into FCBs. */
            if (pos == limit || c <= ' ' || c >= 0x7f || strchr(".:/\\*?\"<>|+=,;[]", c))
                return 0;
            key[pos++] = upper(c);
        }
    }
    if (pos == 1 || (limit == 12 && pos == 9))
        return 0;
    return memcmp(key + 1, "CON ", 4) && memcmp(key + 1, "NUL ", 4) &&
           memcmp(key + 1, "AUX ", 4) && memcmp(key + 1, "PRN ", 4) &&
           !(key[4] >= '1' && key[4] <= '9' && key[5] == ' ' &&
             (!memcmp(key + 1, "COM", 3) || !memcmp(key + 1, "LPT", 3)));
}

int fs_valid(const char *name)
{
    unsigned char key[12];
    return fileKey(name, key);
}

/* Both names may spell the current drive explicitly or implicitly. */
static void resolveDrive(unsigned char *key)
{
    union REGS regs;
    if (!key[0]) {
        regs.x.ax = 0x1900;
        int86(0x21, &regs, &regs);
        key[0] = regs.h.al + 1;
    }
}

int fs_same(const char *a, const char *b)
{
    unsigned char first[12], second[12];
    if (!fileKey(a, first) || !fileKey(b, second))
        return 0;
    resolveDrive(first);
    resolveDrive(second);
    return !memcmp(first, second, sizeof(first));
}

int fs_move(const char *from, const char *to)
{
    unsigned char fcb[37];
    union REGS regs;
    struct SREGS seg;
    int fd;

    /* Aztec rename() first deletes the destination. Issue only DOS FCB
     * rename (17h), which must preserve an occupied destination. */
    memset(fcb, 0, sizeof(fcb));
    if (!fileKey(from, fcb) || !fileKey(to, fcb + 16))
        return -1;
    resolveDrive(fcb);
    resolveDrive(fcb + 16);
    if (fcb[0] != fcb[16])
        return -1;
    /* Refuse the collision explicitly, including on DOS emulators that map
     * FCB rename onto a host rename capable of replacing the target. */
    fd = open(to, O_RDONLY);
    if (fd >= 0) {
        close(fd);
        return -1;
    }
    if (errno != ENOENT)
        return -1;
    segread(&seg);
    regs.x.ds = seg.ss;
    regs.x.dx = (unsigned)fcb;
    regs.x.ax = 0x1700;
    int86(0x21, &regs, &regs);
    return regs.h.al == 0 ? 0 : -1;
}

int fs_exact(void) { return 1; }

int fs_length(const char *name, long *length)
{
    int fd = open(name, O_RDONLY);
    if (fd < 0)
        return 0;
    *length = lseek(fd, 0L, 2);
    return close(fd) == 0 && *length >= 0;
}

/* DOS records the byte length on close. Verify it before publication. */
int fs_setlength(const char *name, long length)
{
    long actual;
    return fs_length(name, &actual) && actual == length;
}
