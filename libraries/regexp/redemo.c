#include <stdio.h>
#include "regexp.h"

/* Reuse the compiled pattern for any number of input strings. */
int main()
{
    const char *err = re_comp("^DISK[0-9][0-9]*$");
    if (err) {
        puts(err);
        return 1;
    }
    puts(re_exec("DISK12") == 1 ? "DISK12 matches" : "No match");
    return 0;
}
