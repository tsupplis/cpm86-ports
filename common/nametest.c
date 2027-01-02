/* Print the results of the file name checks for test.py to compare. */
#include <stdio.h>
#include "filename.h"
#include "stored.h"

int main(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; ++i)
        printf("%d%d%d%s\n", fs_valid_name(argv[i]) != 0,
               stored_name_ok(argv[i]) != 0,
               fs_same(argv[i], "A:BASE.DAT") != 0, name_part(argv[i]));
    return 0;
}
