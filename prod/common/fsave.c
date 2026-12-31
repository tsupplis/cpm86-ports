/* Same-drive replacement for CP/M-86. */
#include "fsave.h"
#include <string.h>
#include <ctype.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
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

FILE *fs_create(char *name, size_t namesize, const char *destination)
{
    const char *p;
    size_t prefix;
    unsigned i;
    int fd;
    FILE *f;

    prefix = 0;
    for (p = destination; *p; ++p)
        if (*p == ':' || *p == '/' || *p == '\\')
            prefix = (size_t)(p - destination) + 1;
    name[0] = 0;
    if (prefix + 13 > namesize)
        return NULL;
    for (i = 0; i < 4096; ++i) {
        memcpy(name, destination, prefix);
        sprintf(name + prefix, "FS%04X.TMP", i);
        if (fs_same(name, destination))
            continue;
        fd = open(name, O_WRONLY | O_CREAT | O_EXCL, 0666);
        if (fd < 0) {
            if (errno == EEXIST)
                continue;
            name[0] = 0;
            return NULL;
        }
        f = fdopen(fd, "w");
        if (f != NULL)
            return f;
        close(fd);
        unlink(name);
        name[0] = 0;
        return NULL;
    }
    name[0] = 0;
    return NULL;
}

/* Reflected CRC-32. The table for a byte is the sum of one table per nibble,
 * which keeps them small. Working on 16-bit halves avoids long shifts, which
 * are slow on the 8086. */
void fs_count(file_stamp *stamp, const char *data, size_t count)
{
    /* Halves of the checksum of the low nibble and of the high nibble. */
    static const unsigned low_low[16] = {
        0x0000, 0x3096, 0x612c, 0x51ba, 0xc419, 0xf48f, 0xa535, 0x95a3,
        0x8832, 0xb8a4, 0xe91e, 0xd988, 0x4c2b, 0x7cbd, 0x2d07, 0x1d91
    };
    static const unsigned low_high[16] = {
        0x0000, 0x7707, 0xee0e, 0x9909, 0x076d, 0x706a, 0xe963, 0x9e64,
        0x0edb, 0x79dc, 0xe0d5, 0x97d2, 0x09b6, 0x7eb1, 0xe7b8, 0x90bf
    };
    static const unsigned high_low[16] = {
        0x0000, 0x1064, 0x20c8, 0x30ac, 0x4190, 0x51f4, 0x6158, 0x713c,
        0x8320, 0x9344, 0xa3e8, 0xb38c, 0xc2b0, 0xd2d4, 0xe278, 0xf21c
    };
    static const unsigned high_high[16] = {
        0x0000, 0x1db7, 0x3b6e, 0x26d9, 0x76dc, 0x6b6b, 0x4db2, 0x5005,
        0xedb8, 0xf00f, 0xd6d6, 0xcb61, 0x9b64, 0x86d3, 0xa00a, 0xbdbd
    };
    register const char *next = data;
    register unsigned low = (unsigned)stamp->crc;
    unsigned high = (unsigned)(stamp->crc >> 16);
    int i, j;
    stamp->size += count;
    while (count--) {
        i = (low ^ *next++) & 255;
        j = i >> 4;
        i &= 15;
        low = (low >> 8 | high << 8) ^ low_low[i] ^ high_low[j];
        high = high >> 8 ^ low_high[i] ^ high_high[j];
    }
    stamp->crc = (unsigned long)high << 16 | low;
}

int fs_count_file(file_stamp *stamp, FILE *fp)
{
    char block[512];
    int n;
    while ((n = read(fileno(fp), block, sizeof(block))) > 0)
        fs_count(stamp, block, n);
    return n == 0;
}

int fs_stamp(const char *name, file_stamp *stamp)
{
    int ok;
    FILE *fp = fopen(name, "r");
    if (!fp)
        return 0;
    stamp->size = 0;
    stamp->crc = ~0UL;
    ok = fs_count_file(stamp, fp);
    if (fclose(fp))
        ok = 0;
    return ok;
}

/* Returns success once the replacement is installed. Cleanup failures keep
 * a recoverable backup and are reported without undoing the new output. */
int fs_commit(const char *temporary, const char *destination,
              const file_stamp *expected, char *backup)
{
    char path[FS_NAME];
    FILE *old, *reserved;
    int exists, status = 0;
    file_stamp observed;

    backup[0] = 0;
    old = fopen(destination, "r");
    exists = old != NULL;
    if (old != NULL) {
        if (fclose(old) != 0)
            return 0;
    } else if (errno != ENOENT) {
        return 0;
    }
    if (expected && exists != (expected->size >= 0))
        return FS_CHANGED;
    if (exists) {
        reserved = fs_create(path, sizeof(path), destination);
        if (reserved == NULL)
            return 0;
        if (fclose(reserved) != 0 || unlink(path) != 0)
            return 0;
        if (rename(destination, path) != 0)
            return 0;
        /* Compare the file actually moved aside, closing the race between
         * inspection and backup. Concurrent CP/M rename refuses a taken name. */
        if (expected) {
            if (!fs_stamp(path, &observed))
                goto restore;
            if (observed.size != expected->size || observed.crc != expected->crc) {
                status = FS_CHANGED;
                goto restore;
            }
        }
    }
    if (rename(temporary, destination) != 0)
        goto restore;
    if (exists && unlink(path) != 0)
        strcpy(backup, path);
    return 1;
restore:
    if (exists && rename(path, destination) != 0) {
        strcpy(backup, path);
        status = 0;
    }
    return status;
}
