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

/* Reflected CRC-32, one nibble at a time to keep the table small. */
void fs_count(file_stamp *stamp, const char *data, size_t count)
{
    static const unsigned long table[16] = {
        0x00000000UL, 0x1db71064UL, 0x3b6e20c8UL, 0x26d930acUL,
        0x76dc4190UL, 0x6b6b51f4UL, 0x4db26158UL, 0x5005713cUL,
        0xedb88320UL, 0xf00f9344UL, 0xd6d6a3e8UL, 0xcb61b38cUL,
        0x9b64c2b0UL, 0x86d3d2d4UL, 0xa00ae278UL, 0xbdbdf21cUL
    };
    unsigned long crc = stamp->crc;
    stamp->size += count;
    while (count--) {
        crc ^= (unsigned char)*data++;
        crc = (crc >> 4) ^ table[(int)crc & 15];
        crc = (crc >> 4) ^ table[(int)crc & 15];
    }
    stamp->crc = crc;
}

int fs_count_rest(file_stamp *stamp, FILE *fp)
{
    char block[256];
    size_t n;
    while ((n = fread(block,1,sizeof(block),fp)) != 0)
        fs_count(stamp,block,n);
    return !ferror(fp);
}

int fs_stamp(const char *name, file_stamp *stamp)
{
    int ok;
    FILE *fp = fopen(name,"r");
    if (!fp) return 0;
    stamp->size = 0;
    stamp->crc = ~0UL;
    ok = fs_count_rest(stamp,fp);
    if (fclose(fp)) ok = 0;
    return ok;
}

/* Returns success once the replacement is installed. Cleanup failures keep
 * a recoverable backup and are reported without undoing the new output. */
int fs_commit(const char *temporary, const char *destination,
              const char *keep, const file_stamp *expected)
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
    if (expected && exists != (expected->size >= 0))
        return FS_CHANGED;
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
            if (!fs_stamp(backup,&observed)) goto restore;
            if (observed.size != expected->size || observed.crc != expected->crc) {
                status = FS_CHANGED;
                goto restore;
            }
        }
    }
    if (rename(temporary, destination) != 0) goto restore;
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
    if (status == FS_CHANGED) return status;
failed:
    fprintf(stderr, "Replacement retained at %s\n", temporary);
    return 0;
}
