#include "option.h"

int option_is(char *text, char *name)
{
    if (*text++ != '-')
        return 0;
    for (; *name; text++, name++)
        if ((*text & 0x5f) != *name)
            return 0;
    return !*text;
}
