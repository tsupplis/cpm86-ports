/* The real utility with an injected failure, printing its exit status:
 * 0 none, 1 closing the new library, 2 renaming it, 3 closing a member. */
#include <stdio.h>
#include <stdlib.h>
#include "fstemp.h"
static FILE *output;
static int mode, renames;
static FILE *test_create(char *name, size_t size, const char *destination)
{
    return output=fs_create(name,size,destination);
}
static FILE *test_fopen(const char *name, const char *flags)
{
    FILE *f=fopen(name,flags);
    if (mode==3 && *flags=='w') output=f;
    return f;
}
static void test_exit(int status)
{
    printf("EXIT %d\n",status);
    exit(status);
}
static int test_close(FILE *f)
{
    int is_output = f==output;
    int result=fclose(f);
    if ((mode==1 || mode==3) && is_output) return EOF;
    return result;
}
static int test_rename(const char *from, const char *to)
{
    if (++renames==2 && mode==2) return -1;
    return rename(from,to);
}
#define fs_create test_create
#define fopen test_fopen
#define exit test_exit
#define fclose test_close
#define rename test_rename
#define main lu_main
#include "lu86.c"
#undef main
int main(int argc, char **argv)
{
    mode=atoi(argv[1]);
    lu_main(argc-1,argv+1);
    return 0;
}
