/* Exercise replacement failures using the target runtime's rename. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "fsave.h"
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
    save_result recovery;
    file_stamp stamp;
    int result;

    need(argc == 2, "mode argument");
    stamp.size = 0;
    stamp.crc = ~0UL;
    fs_count(&stamp, "1234", 4);
    fs_count(&stamp, "56789", 5);
    need(stamp.size == 9 && ~stamp.crc == 0xcbf43926UL, "CRC-32 check vector");
    failure = atoi(argv[1]);
    if (failure == 6) {
        /* Exercise the DOS backend itself, outside the fault injector. */
        need(fs_move("B:BASE.DAT", "B:FS0000.TMP") < 0, "occupied destination");
        puts("SAVE PASS");
        return 0;
    }
    f = fs_create(temp, sizeof(temp), "B:BASE.DAT");
    need(f != NULL && !strncmp(temp, "B:", 2), "same drive temporary");
    need(strcmp(temp, "B:FS0000.TMP"), "existing temporary preserved");
    need(fputs("NEW", f) != EOF && fclose(f) == 0, "finish temporary");
    result = fs_commit(temp, "B:BASE.DAT",
                       failure == 4 ? "B:BASE.BAK" : (failure == 5 ? "b:base.dat" : NULL), NULL, &recovery);
    need(result == (failure == 0 || failure >= 4), "commit result");
    need((recovery.backup[0] != 0) == (failure == 3 || failure == 5), "original recovery name");
    if (!result)
        checkCopy(temp, "NEW");
    if (recovery.backup[0])
        checkCopy(recovery.backup, "OLD");
    if (failure == 4)
        checkCopy("B:BASE.BAK", "OLD");
    if (failure != 3)
        checkCopy("B:BASE.DAT", result ? "NEW" : "OLD");
    puts("SAVE PASS");
    return 0;
}
