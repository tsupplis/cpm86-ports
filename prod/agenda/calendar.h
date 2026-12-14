#ifndef CALENDAR_H
#define CALENDAR_H

typedef struct {
    int year, month, day;
} date_t;

int valid_date(const date_t *date);
int month_days(int year, int month);
int compare_date(const date_t *a, const date_t *b);
int weekday(const date_t *date); /* Monday = 0 */
const char *month_name(int month);
const char *day_name(const date_t *date);
int parse_date(const char *text, date_t *date);
int valid_time(const char *text);
void date_text(char *out, const date_t *date); /* 11 bytes, YYYY-MM-DD */
/* Stop at the calendar limits. A shorter target month clips the day. */
void move_days(date_t *date, int delta);
void move_month(date_t *date, int direction);

#endif
