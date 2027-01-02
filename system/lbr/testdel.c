/* The real DELBR, printing its exit status. With mode 1 closing an extracted
 * file fails. */
#include <stdio.h>
#include <stdlib.h>
static int mode, output;
static int test_creat(const char *name, int access)
{
    return output=creat(name,access);
}
static int test_close(int fd)
{
    int result=close(fd);
    return mode==1 && fd==output ? -1 : result;
}
static void test_exit(int status)
{
    printf("EXIT %d\n",status);
    exit(status);
}
#define creat test_creat
#define close test_close
#define exit test_exit
#define main delbr_main
#include "delbr.c"
#undef main
int main(int argc, char **argv)
{
    mode=atoi(argv[1]);
    delbr_main(argc-1,argv+1);
    return 0;
}
