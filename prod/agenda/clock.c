/* Only the clock adapter depends on the system date representation. */
#include <stdio.h>
#include "util.h"
#include "clock.h"

int read_today(date_t *date)
{
    sysdt_t stamp;
    date_t d;
    if (getdatetime(&stamp) < 0)
        return 0;
    d.year = stamp.year;
    d.month = stamp.mon;
    d.day = stamp.day;
    if (!valid_date(&d))
        return 0;
    *date = d;
    return 1;
}
