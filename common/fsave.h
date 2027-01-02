/* Same-directory replacement for CP/M-86.
 * Callers finish and close the temporary before committing. All names used
 * by rename carry the same drive, since CP/M rename cannot move a file.
 * Header-local, so that a test can make its rename fail. */
#ifndef FSAVE_H
#define FSAVE_H
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include "filename.h"
#include "fstemp.h"

#define FS_NAME 128

/* Returns success once the replacement is installed. Cleanup failures keep
 * a recoverable backup and are reported without undoing the new output. */
static int fs_commit(const char *temporary, const char *destination,
                     const char *keep)
{
    char backup[FS_NAME];
    FILE *old, *reserved;
    int exists;

    old = fopen(destination, "r");
    exists = old != NULL;
    if (old != NULL) {
        if (fclose(old) != 0)
            goto failed;
    } else if (errno != ENOENT) {
        goto failed;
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
    }
    if (rename(temporary, destination) != 0) {
        if (exists && rename(backup, destination) != 0)
            fprintf(stderr, "Previous file retained at %s\n", backup);
        goto failed;
    }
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
failed:
    fprintf(stderr, "Replacement retained at %s\n", temporary);
    return 0;
}
#endif
