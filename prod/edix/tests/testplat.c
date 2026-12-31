/* Aztec C and CP/M side of testfile.c. */
#include <stdio.h>
#include <string.h>
#include "fsave.h"
#include "fsplat.h"
#include "testplat.h"

void setReadError(FILE *file) { file->_flags |= _IOERR; }

int writeText(const char *name, const char *text)
{
    FILE *fp = fopen(name, "w");
    int ok;
    if (!fp)
        return 0;
    ok = fputs(text, fp) != EOF;
    /* Aztec pads the last record. Give the file its declared byte length on
     * kernels that support it, just as an exact-length writer would. */
    return fclose(fp) == 0 && ok && fs_setlength(name, (long)strlen(text));
}

int holdsText(const char *name, const char *text)
{
    char buffer[64];
    unsigned length = strlen(text);
    long bytes;
    int ok;
    FILE *fp;
    if (!fs_length(name, &bytes) || (bytes >= 0 && bytes != (long)length))
        return 0;
    fp = fopen(name, "r");
    if (!fp)
        return 0;
    ok = !length || (fread(buffer, 1, length, fp) == length && !memcmp(buffer, text, length));
    if (ferror(fp))
        ok = 0;
    return fclose(fp) == 0 && ok;
}
