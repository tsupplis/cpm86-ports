/* Gregorian calendar arithmetic uses civil dates, independent of the
 * platform clock, time zones and the range of a signed 32-bit epoch. */
#include <stdio.h>
#include <string.h>
#include "calendar.h"

#define FIRST_YEAR 1
#define LAST_YEAR 9999

int month_days(int year, int month)
{
    static const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (month < 1 || month > 12)
        return 0;
    if (month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0))
        return 29;
    return days[month - 1];
}

int valid_date(const date_t *d)
{
    return d->year >= FIRST_YEAR && d->year <= LAST_YEAR &&
           d->day >= 1 && d->day <= month_days(d->year, d->month);
}

int compare_date(const date_t *a, const date_t *b)
{
    if (a->year != b->year)
        return a->year - b->year;
    if (a->month != b->month)
        return a->month - b->month;
    return a->day - b->day;
}

/* Jan 1 of year 1 was Monday. Each complete year advances one
 * weekday plus its leap day, keeping the sum within a 16-bit int. */
int weekday(const date_t *d)
{
    int y = d->year - 1, m;
    int n = y + y / 4 - y / 100 + y / 400 + d->day - 1;
    for (m = 1; m < d->month; ++m)
        n += month_days(d->year, m);
    return n % 7;
}

const char *month_name(int month)
{
    static const char *names[] = {
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December"
    };
    return names[month - 1];
}

const char *day_name(const date_t *d)
{
    static const char *names[] = {
        "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"
    };
    return names[weekday(d)];
}

static int digits(const char *s, int count)
{
    int value = 0;
    while (count--) {
        if (*s < '0' || *s > '9')
            return -1;
        value = value * 10 + *s++ - '0';
    }
    return value;
}

int parse_date(const char *s, date_t *date)
{
    date_t d;
    if (strlen(s) != 10 || s[4] != '-' || s[7] != '-')
        return 0;
    d.year = digits(s, 4);
    d.month = digits(s + 5, 2);
    d.day = digits(s + 8, 2);
    if (!valid_date(&d))
        return 0;
    *date = d;
    return 1;
}

int valid_time(const char *s)
{
    int hour, minute;
    if (strlen(s) != 5 || s[2] != ':')
        return 0;
    hour = digits(s, 2);
    minute = digits(s + 3, 2);
    return hour >= 0 && hour < 24 && minute >= 0 && minute < 60;
}

void date_text(char *out, const date_t *d)
{
    sprintf(out, "%04d-%02d-%02d", d->year, d->month, d->day);
}

void move_month(date_t *d, int direction)
{
    int last;
    if (direction > 0 && d->month == 12) {
        if (d->year == LAST_YEAR)
            return;
        ++d->year;
        d->month = 1;
    } else if (direction < 0 && d->month == 1) {
        if (d->year == FIRST_YEAR)
            return;
        --d->year;
        d->month = 12;
    } else
        d->month += direction;
    last = month_days(d->year, d->month);
    if (d->day > last)
        d->day = last;
}

void move_days(date_t *d, int delta)
{
    while (delta > 0) {
        if (d->day < month_days(d->year, d->month))
            ++d->day;
        else {
            if (d->year == LAST_YEAR && d->month == 12)
                return;
            move_month(d, 1);
            d->day = 1;
        }
        --delta;
    }
    while (delta < 0) {
        if (d->day > 1)
            --d->day;
        else {
            if (d->year == FIRST_YEAR && d->month == 1)
                return;
            move_month(d, -1);
            d->day = month_days(d->year, d->month);
        }
        ++delta;
    }
}
