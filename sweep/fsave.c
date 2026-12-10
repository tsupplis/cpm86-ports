/* CP/M same-drive replacement, adapted from EDIX (see LICENSE.md). */
#include "fsave.h"
#include "attrs.h"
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
        if (unlink(name) == 0)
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

static int fs_tail(file_stamp *stamp, FILE *fp, long remaining)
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

static int fs_matches(const char *path, const file_stamp *expected)
{
    file_stamp observed;
    return fs_stamp(path, &observed) && observed.size == expected->size &&
           observed.crc == expected->crc;
}

/* Only rename into a free name. The old destination remains recoverable
 * until the installed contents and attributes have been checked. Classic CP/M may clear
 * attribute bits during rename, so set them on the final name. */
int fs_commit(const char *destination, const file_stamp *expected, int previous_flags, int flags,
              const file_stamp *verified, CopyReport *report)
{
    FILE *reserved;
    char backup[PATH_LEN], temporary[PATH_LEN];
    int status = COPY_INSTALL;
    int current = attrs_read(destination);
    if (current >= 0 && (current & ATTR_RO))
        return COPY_PROTECTED;
    if (current != previous_flags)
        return COPY_INSTALL;

    if (current != ATTR_ABSENT) {
        reserved = fs_create(backup, sizeof(backup), destination);
        if (!reserved) {
            strcpy(report->backup, backup);
            return COPY_INSTALL;
        }
        if (fclose(reserved) != 0 || unlink(backup) != 0) {
            strcpy(report->backup, backup);
            return COPY_INSTALL;
        }
        if (attrs_read(destination) != previous_flags || rename(destination, backup) != 0)
            return COPY_INSTALL;
        strcpy(report->backup, backup);
        if (!fs_matches(backup, expected))
            goto restore;
    }
    strcpy(temporary, report->temporary);
    if (rename(temporary, destination) != 0)
        goto restore;
    report->temporary[0] = 0;
    /* A second process can write the visible staging file while we check
     * the source or the backup. Verify it under its final name before
     * applying read-only protection or discarding the old destination. */
    if (!fs_matches(destination, verified))
        status = COPY_VERIFY;
    /* On metadata failure, move our installed file back to its recovery
     * name if it is still writable and unchanged. Otherwise retain both
     * versions and report the exact names rather than deleting either. */
    else if (!attrs_write(destination, flags)) {
        current = attrs_read(destination);
        if (current < 0 || (current & ATTR_RO) || !fs_matches(destination, verified))
            return COPY_FLAGS;
        status = COPY_FLAGS;
    } else {
        if (report->backup[0] && unlink(backup) == 0)
            report->backup[0] = 0;
        return COPY_OK;
    }
    if (rename(destination, temporary) == 0)
        strcpy(report->temporary, temporary);
    else
        return status;

restore:
    if (report->backup[0] && rename(backup, destination) == 0) {
        report->backup[0] = 0;
        if (!attrs_write(destination, previous_flags))
            return COPY_FLAGS;
    }
    return status;
}
