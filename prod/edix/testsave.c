/* Exercise replacement failures using the target runtime's rename. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "fsave.h"
#include "fsplat.h"
static int calls, failure;
/* The first rename moves the original aside. The second installs the edit.
 * Mode 3 fails both installation and the attempt to restore the original. */
int faulty_rename(const char *from, const char *to)
{
    calls++;
    if (calls == failure || (failure == 3 && calls == 2))
        return -1;
    return fs_move(from, to);
}

static void need(int ok, char *message)
{
    if (!ok) {
        printf("FAIL: %s\n", message);
        exit(1);
    }
}

/* CP/M can pad a record. The host checks the full file, while this
 * client verifies that the name returned by the transaction opens it. */
static void checkCopy(const char *name, const char *expected)
{
    char buf[3];
    FILE *f = fopen(name, "r");
    need(f && fread(buf, 1, 3, f) == 3 && !ferror(f) &&
         !memcmp(buf, expected, 3), "recovery file contents");
    need(!fclose(f), "close recovery file");
}

int main(int argc, char **argv)
{
    FILE *f;
    char temp[FS_NAME];
    char recovery[FS_NAME];
    int result;

    need(argc == 2, "mode argument");
    failure = atoi(argv[1]);
    if (failure == 4) {
        /* Exercise the DOS backend itself, outside the fault injector. */
        need(fs_move("B:BASE.DAT", "B:FS0000.TMP") < 0, "occupied destination");
        puts("SAVE PASS");
        return 0;
    }
    need(fs_create(&f, temp, sizeof(temp), "B:BASE.DAT", 0) == SAVE_EXISTS, "existing file needs consent");
    need(fs_create(&f, temp, sizeof(temp), "B:BASE.DAT", 1) == SAVE_OK && !strncmp(temp, "B:", 2), "same drive temporary");
    need(strcmp(temp, "B:FS0000.TMP"), "existing temporary preserved");
    need(fputs("NEW", f) != EOF && fclose(f) == 0, "finish temporary");
    /* A length can only be adjusted within the last 128-byte record. */
    need(!fs_finish(temp, 200L), "short temporary refused");
    need(fs_finish(temp, 3L), "complete temporary accepted");
    result = fs_commit(temp, "B:BASE.DAT", recovery);
    need(result == (failure ? SAVE_ERROR : SAVE_OK), "commit result");
    need((*recovery != 0) == (failure == 3), "original recovery name");
    if (failure)
        checkCopy(temp, "NEW");
    if (*recovery)
        checkCopy(recovery, "OLD");
    if (failure != 3)
        checkCopy("B:BASE.DAT", failure ? "OLD" : "NEW");
    puts("SAVE PASS");
    return 0;
}
