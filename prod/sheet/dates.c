/* Gregorian calendar arithmetic for the IBM VisiCalc epoch, 1979-01-01.
 * Use long for serial days on the 16-bit target. */
#include <math.h>
#include "funcs.h"

static long year_start(long year)
{
    long y = year - 1;
    return 365 * y + y / 4 - y / 100 + y / 400;
}

static int month_days(long year, int month)
{
    static const char lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return lengths[month - 1] +
           (month == 2 && year_start(year + 1) - year_start(year) == 366);
}

int date_value(int id, const double *args, double *value)
{
    long year, days, seconds;
    int y, month, d;
    double x = args[0];
    if (id == F_HMS) {
        *value = (x * 3600 + args[1] * 60 + args[2]) / 86400;
        return 1;
    }
    if (id == F_HOUR || id == F_MINUTE || id == F_SECOND) {
        /* Recover whole seconds despite rounding when the serial was saved. */
        seconds = (long)floor((x - floor(x)) * 86400 + 0.0000001) % 86400;
        if (id == F_HOUR)
            *value = seconds / 3600;
        else if (id == F_MINUTE)
            *value = seconds / 60 % 60;
        else
            *value = seconds % 60;
        return 1;
    }
    if (id == F_MDY || id == F_VMDY) {
        if (x != floor(x) || args[1] != floor(args[1]) || args[2] != floor(args[2]) ||
            fabs(x) > 120000 || fabs(args[1]) > 3660000 || args[2] < 1 || args[2] > 9999)
            return 0;
        year = (long)args[2];
        if (id == F_VMDY &&
            (x < 1 || x > 12 || args[1] < 1 || args[1] > month_days(year, (int)x)))
            return 0;
        /* MDY carries out-of-range months across years, then counts day 1
         * from the start of that month. VMDY has already rejected overflow. */
        year += (long)floor((x - 1) / 12);
        month = (int)(x - 12 * (year - (long)args[2]));
        if (year < 1 || year > 9999)
            return 0;
        days = year_start(year) + (long)args[1] - 1;
        while (--month)
            days += month_days(year, month);
        if (days < 0 || days >= year_start(10000L))
            return 0;
        *value = days - year_start(1979L);
        return 1;
    }
    if (!date_parts(x, &y, &month, &d))
        return 0;
    *value = id == F_YEAR ? y : id == F_MONTH ? month : d;
    return 1;
}

/* Decompose a serial without changing the worksheet epoch. A fractional day
 * displays the same calendar date as its midnight. */
int date_parts(double x, int *y, int *m, int *d)
{
    long days, low, high, year;
    int month;
    x = floor(x) + year_start(1979L);
    if (x < 0 || x >= year_start(10000L))
        return 0;
    days = (long)x;
    low = 1;
    high = 10000;
    while (high - low > 1) {
        year = (low + high) / 2;
        if (year_start(year) <= days)
            low = year;
        else
            high = year;
    }
    days -= year_start(low);
    month = 1;
    while (days >= month_days(low, month)) {
        days -= month_days(low, month);
        ++month;
    }
    *y = (int)low;
    *m = month;
    *d = (int)days + 1;
    return 1;
}
