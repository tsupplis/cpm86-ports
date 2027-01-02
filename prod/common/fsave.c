/* Same-drive replacement for CP/M-86. */
#include "fsave.h"
#include "crc32.h"
#include <string.h>
#include <errno.h>
#include <unistd.h>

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
