/* Same-drive replacement for CP/M-86. */
#include "fsave.h"
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <cpm.h>

/* Use the runtime's 8.3 identity, including its extension truncation. */
static int fs_same(const char *a, const char *b)
{
    unsigned char first[36], second[36];
    int user = fcbinit((char *)a, first);
    return user >= 0 && user == fcbinit((char *)b, second) &&
           !memcmp(first, second, 12); /* drive, basename, extension */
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

/* Returns success once the replacement is installed. Cleanup failures keep
 * a recoverable backup and are reported without undoing the new output. */
static int commit(const char *temporary, const char *destination, const char *keep,
                  const file_stamp *expected, file_stamp *conflict)
{
    char backup[FS_NAME];
    FILE *old, *reserved;
    int exists, status = 0;
    file_stamp observed;

    old = fopen(destination, "r");
    exists = old != NULL;
    if (old != NULL) {
        if (fclose(old) != 0)
            goto failed;
    } else if (errno != ENOENT) {
        goto failed;
    }
    if (expected && exists != (expected->size >= 0)) {
        if (conflict) {
            conflict->size = -1;
            if (exists && !fs_stamp(destination, conflict))
                goto failed;
        }
        return FS_CHANGED;
    }
    backup[0] = 0;
    if (exists) {
        reserved = fs_create(backup, sizeof(backup), destination);
        if (reserved == NULL)
            goto failed;
        if (fclose(reserved) != 0 || unlink(backup) != 0)
            goto failed;
        if (rename(destination, backup) != 0)
            goto failed;
        /* Compare the file actually moved aside, closing the race between
         * inspection and backup. Concurrent CP/M rename refuses a taken name. */
        if (expected) {
            if (!fs_stamp(backup, &observed))
                goto restore;
            if (observed.size != expected->size || observed.crc != expected->crc) {
                if (conflict)
                    *conflict = observed;
                status = FS_CHANGED;
                goto restore;
            }
        }
    }
    if (rename(temporary, destination) != 0)
        goto restore;
    if (exists) {
        if (keep != (const char *)0) {
            if (fs_same(keep, destination)) {
                fprintf(stderr, "Backup retained at %s\n", backup);
                return 1;
            }
            old = fopen(keep, "r");
            if (old != NULL) {
                fclose(old);
                if (unlink(keep) != 0) {
                    fprintf(stderr, "Backup retained at %s\n", backup);
                    return 1;
                }
            }
            if (rename(backup, keep) != 0)
                fprintf(stderr, "Backup retained at %s\n", backup);
        } else if (unlink(backup) != 0) {
            fprintf(stderr, "Backup retained at %s\n", backup);
        }
    }
    return 1;
restore:
    if (exists && rename(backup, destination) != 0) {
        fprintf(stderr, "Previous file retained at %s\n", backup);
        status = 0;
    }
    if (status == FS_CHANGED)
        return status;
failed:
    fprintf(stderr, "Replacement retained at %s\n", temporary);
    return 0;
}

int fs_commit(const char *temporary, const char *destination, const char *keep,
              const file_stamp *expected)
{
    return commit(temporary, destination, keep, expected, NULL);
}

int fs_replace(const char *temporary, const char *destination, const file_stamp *expected,
               file_stamp *conflict)
{
    return commit(temporary, destination, NULL, expected, conflict);
}
