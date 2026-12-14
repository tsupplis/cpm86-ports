/* VT52 console painter. The bottom three rows belong to details, hints
 * and prompts. Never print in column 80 on the last line. */
#include <stdio.h>
#include <string.h>
#include "conio.h"
#include "keys.h"
#include "screen.h"

#define NORMAL   "\033bG\033c@"
#define TITLE    "\033b@\033cB"
#define SELECTED "\033b@\033cG"
#define ACCENT   "\033bC\033c@"
#define WIDTH 79
#define SIDE 39

/* Attribute changes also invalidate a row. A calendar highlight is
 * painted separately, so its two affected rows are explicitly dirtied. */
static char previous[INPUT_ROW][WIDTH + 1];
static const char *colors[INPUT_ROW];
static int highlight;

static void reset_screen(void)
{
    cputs(NORMAL);
    clrscr();
    memset(colors, 0, sizeof(colors));
    highlight = -1;
}

void screen_open(void)
{
    keys_open();
    reset_screen();
}

void screen_close(void)
{
    cputs(NORMAL);
    clrscr();
    keys_close();
}

static void line(int row, const char *text, const char *style)
{
    if (row < INPUT_ROW) {
        if (colors[row] == style && !strcmp(previous[row], text))
            return;
        colors[row] = style;
        strcpy(previous[row], text);
    }
    gotoxy(row, 0);
    cputs((char *)style);
    clreol();
    cputs((char *)text);
    cputs(NORMAL);
}

/* Copy a caption into the space-padded calendar without terminating
 * the line before the schedule in the right column. */
static void caption(char *row, const char *label)
{
    memcpy(row, label, strlen(label));
}

/* Month overview uses six fixed weeks. Assemble rows at their final
 * width before painting so an unchanged week costs no terminal output. */
static void month_view(const book_t *book, const view_t *v)
{
    date_t d;
    char marks[32], text[80], field[80], stamp[11];
    int i, row, day, offset, last, column, tasks = 0, appointments = 0;
    const entry_t *e;

    d = v->date;
    memset(marks, ' ', sizeof(marks));
    for (i = 0; i < book->count; ++i) {
        e = &book->items[i];
        if (d.year != e->date.year || d.month != e->date.month)
            continue;
        marks[e->date.day] = '*';
        if (e->kind == TASK && !e->done)
            ++tasks;
        if (e->kind == APPT)
            ++appointments;
    }
    last = month_days(d.year, d.month);
    d.day = 1;
    offset = weekday(&d);
    day_title(field, &v->date);
    sprintf(text, "  %-10s %04d                      %s", month_name(d.month), d.year, field);
    line(2, text, ACCENT);
    for (row = 0; row < PAGE_ROWS; ++row) {
        memset(text, ' ', SIDE);
        text[SIDE] = 0;
        if (!row)
            caption(text, "  Mo   Tu   We   Th   Fr   Sa   Su");
        else if (row <= 6) {
            for (i = 0; i < 7; ++i) {
                day = (row - 1) * 7 + i - offset + 1;
                if (day > 0 && day <= last) {
                    sprintf(field, "%2d%c", day, marks[day]);
                    memcpy(text + 2 + i * 5, field, 3);
                }
            }
        } else if (row == 8)
            caption(text, "  *  Entry on this date");
        else if (row == 10 || row == 11) {
            if (row == 10)
                sprintf(field, "  %3d  Appointments this month", appointments);
            else
                sprintf(field, "  %3d  Open tasks this month", tasks);
            caption(text, field);
        } else if (row == 14)
            caption(text, "  PgUp/PgDn  Change month");
        else if (row == 15)
            caption(text, "  Enter      Open day");
        text[SIDE - 3] = '|';
        if (!row)
            sprintf(text + SIDE, "Schedule   %d %s", v->count, v->count == 1 ? "entry" : "entries");
        else if (row == PAGE_ROWS - 1 && v->count > row)
            sprintf(text + SIDE, "+ %d more, Enter for day", v->count - row + 1);
        else if (row <= v->count) {
            entry_text(field, &book->items[v->rows[row - 1]]);
            if (strlen(field) > WIDTH - SIDE) {
                field[WIDTH - SIDE - 1] = '>';
                field[WIDTH - SIDE] = 0;
            }
            strcpy(text + SIDE, field);
        } else if (row == 1)
            strcpy(text + SIDE, "No entries.");
        line(row + 3, text, row == 0 ? ACCENT : NORMAL);
    }
    i = offset + v->date.day - 1;
    highlight = 4 + i / 7;
    column = 2 + 5 * (i % 7);
    gotoxy(highlight, column);
    cputs(SELECTED);
    sprintf(stamp, "%2d%c", v->date.day, marks[v->date.day]);
    cputs(stamp);
    cputs(NORMAL);
}

static void list_view(const book_t *book, const view_t *v)
{
    char text[80], field[TEXT_LEN + 9], stamp[11];
    int i, at, start = v->selected / PAGE_ROWS * PAGE_ROWS;
    const entry_t *e;

    if (v->mode == TASKS)
        sprintf(text, " Due date    Priority and task                       %d of %d",
                v->count ? v->selected + 1 : 0, v->count);
    else {
        day_title(field, &v->date);
        sprintf(text, " %s     %d of %d", field, v->count ? v->selected + 1 : 0, v->count);
    }
    line(2, text, ACCENT);
    for (i = 0; i < PAGE_ROWS; ++i) {
        at = start + i;
        text[0] = 0;
        if (at < v->count) {
            e = &book->items[v->rows[at]];
            entry_text(field, e);
            if (v->mode == TASKS) {
                date_text(stamp, &e->date);
                sprintf(text, "%s %s", stamp, field);
            } else
                strcpy(text, field);
        } else if (!v->count && !i)
            strcpy(text, v->mode == TASKS ? "  Press T to add a task." : "No entries.");
        line(i + 3, text, at == v->selected && v->count ? SELECTED : NORMAL);
    }
}

void screen_draw(const book_t *book, const view_t *v, const char *name, const char *message)
{
    char text[80];
    if (highlight >= 0) {
        colors[highlight] = NULL;
        highlight = -1;
    }
    sprintf(text, " AGENDA   %s%s    %d/%d    ? Help    S Save    Q Quit",
            *name ? name : "Untitled", book->dirty ? " *" : "", book->count, MAX_ENTRIES);
    line(0, text, TITLE);
    line(1, v->mode == MONTH ? " [M Month]    D Day      V Tasks       / Go to date    Y Today" :
            v->mode == DAY ? "  M Month    [D Day]     V Tasks       / Go to date    Y Today" :
                             "  M Month     D Day     [V Tasks]      / Go to date    Y Today", NORMAL);
    if (v->mode == MONTH)
        month_view(book, v);
    else
        list_view(book, v);
    if (v->mode == MONTH)
        strcpy(text, " Arrows move   J/K Week   Tab Switch view   E Export day");
    else if (v->count)
        entry_text(text, &book->items[v->rows[v->selected]]);
    else
        strcpy(text, " A Appointment    N Note    T Task");
    line(21, text, ACCENT);
    line(22, message ? message : v->mode == MONTH ?
         " A Appointment   N Note   T Task   F Find   G Next   O Open   W Save as" :
         " A Add  N Note  T Task  Enter Edit  R Reschedule  Space Done  X Delete  Z Undo",
         NORMAL);
    line(INPUT_ROW, "Ready", NORMAL);
}

void show_help(void)
{
    static const char *help[] = {
        " AGENDA   |   Keyboard reference",
        "",
        " M / D / V      Month / Day / Tasks        Tab    Cycle views",
        " /              Go to YYYY-MM-DD           Y      Today",
        " Left / Right   Previous / next day",
        " Up/K Down/J    Week in Month, entry in Day or Tasks",
        " PgUp / PgDn    Change month or move one list page",
        " Home / End     First / last day of month or list entry",
        "",
        " A / N / T      New appointment / note / task on selected date",
        " Enter          Open day from Month, edit selected entry in lists",
        " R              Change date and appointment time",
        " Space          Complete or reopen a task    X     Delete with confirmation",
        " Z              Undo last change             Esc   Cancel input",
        " F / G          Find text in all entries / repeat",
        "",
        " O              Open .AGD                    S     Save",
        " W              Save as new .AGD             E     Export day to new .TXT",
        " Q              Quit, confirming unsaved changes",
        "",
        " Tasks are due on their entry date. P1 is the highest priority.",
        NULL
    };
    int i;
    reset_screen();
    for (i = 0; help[i]; ++i)
        line(i, help[i], i ? NORMAL : TITLE);
    line(INPUT_ROW, "Press any key to return", NORMAL);
    read_key();
    reset_screen();
}
