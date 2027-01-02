/* Check of file names stored in archives, for CP/M-86 and DOS. */
#include "stored.h"
#include <string.h>

int stored_name_ok(const char *name)
{
    if (!*name || *name == '.')
        return 0;
    for (; *name; ++name)
        if ((unsigned char)*name < ' ' || (unsigned char)*name >= 127 ||
            strchr("?*:/\\", *name))
            return 0;
    return 1;
}

char *name_part(const char *name)
{
    const char *p;

    for (p = name; *p; ++p)
        if (strchr("/:\\", *p))
            name = p + 1;
    return (char *)name;
}
