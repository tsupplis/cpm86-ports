/* Same-drive replacement for EDIX. */
#include "fsave.h"
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>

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

/* Reflected CRC-32, one nibble at a time to keep the table small. */
void fs_count(file_stamp *stamp, const char *data, size_t count)
{
    static const unsigned long table[16] = {0x00000000UL, 0x1db71064UL, 0x3b6e20c8UL, 0x26d930acUL,
                                            0x76dc4190UL, 0x6b6b51f4UL, 0x4db26158UL, 0x5005713cUL,
                                            0xedb88320UL, 0xf00f9344UL, 0xd6d6a3e8UL, 0xcb61b38cUL,
                                            0x9b64c2b0UL, 0x86d3d2d4UL, 0xa00ae278UL, 0xbdbdf21cUL};
    unsigned long crc = stamp->crc;
    stamp->size += count;
    while (count--) {
        crc ^= (unsigned char)*data++;
        crc = (crc >> 4) ^ table[(int)crc & 15];
        crc = (crc >> 4) ^ table[(int)crc & 15];
    }
    stamp->crc = crc;
}

/* Fingerprint the unread tail. remaining is a logical byte count on
 * exact-length systems and -1 when only physical records are available. */
int fs_tail(file_stamp *stamp, FILE *fp, long remaining)
{
    char block[256];
    size_t n;
    while (remaining != 0) {
        n = sizeof(block);
        if (remaining > 0 && remaining < (long)n)
            n = (size_t)remaining;
        n = fread(block, 1, n, fp);
        if (!n)
            break;
        fs_count(stamp, block, n);
        if (remaining > 0)
            remaining -= n;
    }
    return remaining <= 0 && !ferror(fp);
}

int fs_stamp(const char *name, file_stamp *stamp)
{
    int ok;
    long length;
    FILE *fp = fopen(name, "r");
    if (!fp)
        return 0;
    stamp->size = 0;
    stamp->crc = ~0UL;
    ok = fs_length(name, &length) && fs_tail(stamp, fp, length);
    if (fclose(fp))
        ok = 0;
    return ok;
}

/* Keep storage independent of the console. The caller needs the actual
 * recovery names even after a complete screen redraw. */
int fs_commit(const char *temporary, const char *destination, const char *keep,
              const file_stamp *expected, save_result *result)
{
    char backup[FS_NAME];
    FILE *old, *reserved;
    int exists, status = 0;

    result->backup[0] = 0;
    old = fopen(destination, "r");
    exists = old != NULL;
    if (exists) {
        if (fclose(old))
            return 0;
    } else if (errno != ENOENT)
        return 0;
    if (expected && exists != (expected->size >= 0)) {
        result->observed.size = -1;
        if (exists && !fs_stamp(destination, &result->observed))
            return 0;
        return FS_CHANGED;
    }
    if (exists) {
        reserved = fs_create(backup, sizeof(backup), destination);
        if (!reserved || fclose(reserved) || unlink(backup))
            return 0;
        if (fs_move(destination, backup))
            return 0;
        /* Compare the file actually moved aside. A change between the
         * initial check and the move still requires confirmation. */
        if (expected) {
            if (!fs_stamp(backup, &result->observed))
                goto restore;
            if (result->observed.size != expected->size || result->observed.crc != expected->crc) {
                status = FS_CHANGED;
                goto restore;
            }
        }
    }
    if (fs_move(temporary, destination))
        goto restore;

    /* Once installed, a failure to dispose of the old version must not
     * cause the caller to retry a successful save. */
    if (!exists)
        return 1;
    if (!keep) {
        if (unlink(backup))
            strcpy(result->backup, backup);
    } else {
        if (fs_same(keep, destination))
            goto retained;
        old = fopen(keep, "r");
        if (old && (fclose(old) || unlink(keep)))
            goto retained;
        if (fs_move(backup, keep))
            goto retained;
    }
    return 1;
retained:
    strcpy(result->backup, backup);
    return 1;
restore:
    if (exists && fs_move(backup, destination)) {
        strcpy(result->backup, backup);
        return 0;
    }
    return status;
}
