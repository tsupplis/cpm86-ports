/* Same-drive replacement for CP/M-86. */
#include "fsave.h"
#include "crc32.h"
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

void fs_count(file_stamp *stamp, const char *data, size_t count)
{
    stamp->size += count;
    crc32_add(&stamp->crc, data, count);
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
