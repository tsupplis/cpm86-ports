#include <stdio.h>
#include "rksource.h"

static FILE *file;

int file_open(char *name)
{
    file = fopen(name, "r");
    return file != NULL;
}

int file_next(void)
{
    return getc(file);
}

void file_close(void)
{
    if (file)
        fclose(file);
    file = NULL;
}
