/* Same-drive replacement for EDIX. */
#include "fsave.h"
#include "fsplat.h"
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>

/* Set exists, or return zero if the system cannot tell. */
static int inspect(const char *name, int *exists)
{
    FILE *fp = fopen(name, "r");
    *exists = fp != NULL;
    return fp ? !fclose(fp) : errno == ENOENT;
}

int fs_create(FILE **file, char *name, size_t namesize, const char *destination, int replace)
{
    const char *p;
    size_t prefix;
    unsigned i;
    int fd, exists;

    if (!replace) {
        if (!inspect(destination, &exists))
            return SAVE_ERROR;
        if (exists)
            return SAVE_EXISTS;
    }
    prefix = 0;
    for (p = destination; *p; ++p)
        if (*p == ':' || *p == '/' || *p == '\\')
            prefix = (size_t)(p - destination) + 1;
    name[0] = 0;
    if (prefix + 13 > namesize)
        return SAVE_ERROR;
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
            return errno == ENOENT ? SAVE_NO_PATH : SAVE_ERROR;
        }
        *file = fdopen(fd, "w");
        if (*file)
            return SAVE_OK;
        close(fd);
        unlink(name);
        name[0] = 0;
        return SAVE_ERROR;
    }
    name[0] = 0;
    return SAVE_ERROR;
}

FILE *fs_open(const char *name, long *length)
{
    FILE *fp = fopen(name, "r");
    if (fp && !fs_length(name, length)) {
        fclose(fp);
        errno = EIO;
        fp = NULL;
    }
    return fp;
}

int fs_discard(const char *temporary) { return unlink(temporary); }

/* Read the temporary back. CP/M can continue after a bad sector, and a second
 * read reports it again. Record-only kernels count the padding too. */
int fs_finish(const char *temporary, long size)
{
    char block[256];
    long remaining, total = 0;
    unsigned n;
    int ok;
    FILE *fp;
    if (!fs_setlength(temporary, size))
        return 0;
    fp = fs_open(temporary, &remaining);
    if (!fp)
        return 0;
    while (remaining != 0) {
        n = sizeof(block);
        if (remaining > 0 && remaining < (long)n)
            n = (unsigned)remaining;
        n = fread(block, 1, n, fp);
        if (!n)
            break;
        total += n;
        if (remaining > 0)
            remaining -= n;
    }
    ok = !ferror(fp) && (fs_exact() ? total == size : total >= size);
    if (fclose(fp))
        ok = 0;
    return ok;
}

/* The original is moved aside only for the two renames. */
int fs_commit(const char *temporary, const char *destination, char *backup)
{
    char aside[FS_NAME];
    FILE *reserved;
    int exists, status;

    *backup = 0;
    if (!inspect(destination, &exists))
        return SAVE_ERROR;
    if (!exists)
        return fs_move(temporary, destination) ? SAVE_ERROR : SAVE_OK;

    status = fs_create(&reserved, aside, sizeof(aside), destination, 1);
    if (status != SAVE_OK)
        return status;
    status = fclose(reserved);
    if (unlink(aside) || status || fs_move(destination, aside))
        return SAVE_ERROR;
    if (fs_move(temporary, destination)) {
        if (fs_move(aside, destination))
            strcpy(backup, aside);
        return SAVE_ERROR;
    }
    /* Once installed, a failure to dispose of the old version must not
     * cause the caller to retry a successful save. */
    if (unlink(aside))
        strcpy(backup, aside);
    return SAVE_OK;
}
