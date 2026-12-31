/* AGENDA owns one document, one reversible change and one terminal
 * session. The view holds indices only, rebuilt after each mutation. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "clock.h"
#include "files.h"
#include "keys.h"
#include "editor.h"
#include "screen.h"

static book_t book;
static undo_t undo;
static view_t view;
static char query[TEXT_LEN + 1];

static int current(void)
{
    return view.count ? view.rows[view.selected] : -1;
}

/* A task carries its due date into Day, Month and the daily export. */
static void select_row(int row)
{
    if (row >= view.count)
        row = view.count - 1;
    view.selected = row < 0 ? 0 : row;
    if (view.mode == TASKS && view.count)
        view.date = book.items[current()].date;
}

/* Prefer a specific record after editing. Otherwise place the task
 * cursor at the first due date on or after the date being visited. */
static void show_view(int mode, int preferred)
{
    int i, row = -1;
    const entry_t *e;

    view.mode = mode;
    view.count = 0;
    for (i = 0; i < book.count; ++i) {
        e = &book.items[i];
        if (mode == TASKS ? e->kind != TASK : compare_date(&e->date, &view.date) != 0)
            continue;
        if (i == preferred || (row < 0 && compare_date(&e->date, &view.date) >= 0))
            row = view.count;
        view.rows[view.count++] = i;
    }
    select_row(row < 0 ? view.count - 1 : row);
}

static void visit(int days)
{
    move_days(&view.date, days);
    show_view(view.mode == MONTH ? MONTH : DAY, -1);
}

static void navigate(int key)
{
    int step = key == K_UP || key == K_PGUP || key == K_HOME ? -1 : 1;
    if (key == K_LEFT || key == K_RIGHT) {
        visit(key == K_LEFT ? -1 : 1);
        return;
    }
    if (view.mode == MONTH) {
        if (key == K_HOME || key == K_END)
            view.date.day = key == K_HOME ? 1 : month_days(view.date.year, view.date.month);
        else if (key == K_PGUP || key == K_PGDN)
            move_month(&view.date, step);
        else
            move_days(&view.date, step * 7);
        show_view(MONTH, -1);
    } else if (key == K_HOME || key == K_END)
        select_row(key == K_HOME ? 0 : view.count - 1);
    else {
        if (key == K_PGUP || key == K_PGDN)
            step *= PAGE_ROWS;
        select_row(view.selected + step);
    }
}

static const char *go_date(int today)
{
    char text[11];
    if (today) {
        if (!read_today(&view.date))
            return "Clock unavailable - use / to select a date";
    } else {
        text[0] = 0;
        if (!edit_line("Date YYYY-MM-DD: ", text, 10))
            return NULL;
        if (!parse_date(text, &view.date))
            return "Invalid date - use YYYY-MM-DD";
    }
    visit(0);
    return NULL;
}

/* Collect the entire edit in a scratch record. Even a late cancellation
 * leaves the book, the old selection and the undo slot untouched. */
static const char *edit_entry(int key)
{
    int at = -1, mode = view.mode;
    char input[11];
    entry_t item;

    if (key == APPT || key == NOTE || key == TASK) {
        if (book.count == MAX_ENTRIES)
            return "Agenda full";
        memset(&item, 0, sizeof(item));
        item.kind = key;
        item.date = view.date;
        if (mode != TASKS || key != TASK)
            mode = DAY;
    } else {
        if (mode == MONTH || !view.count)
            return "Select an entry in Day or Tasks";
        at = current();
        item = book.items[at];
    }

    if (key == 'X') {
        if (!confirm("Delete selected entry?"))
            return NULL;
        change_entry(&book, &undo, at, NULL);
        show_view(mode, -1);
        return "Deleted - Z to undo";
    }
    if (key == ' ') {
        if (item.kind != TASK)
            return "Select a task to change completion";
        item.done = !item.done;
    } else {
        if (key == 'R') {
            input[0] = 0;
            if (!edit_line("New date YYYY-MM-DD: ", input, 10))
                return NULL;
            if (!parse_date(input, &item.date))
                return "Invalid date - entry unchanged";
        }
        if (item.kind == APPT) {
            if (!edit_line("Time HH:MM: ", item.time, 5))
                return NULL;
            if (!valid_time(item.time))
                return "Invalid time - use 00:00 to 23:59";
        }
        if (key != 'R') {
            if (item.kind == TASK) {
                input[0] = item.priority;
                input[1] = 0;
                if (!edit_line("Priority 1-3: ", input, 1))
                    return NULL;
                if (*input < '1' || *input > '3')
                    return "Use priority 1, 2 or 3";
                item.priority = *input;
            }
            if (!edit_line(item.kind == TASK ? "Task: " : item.kind == NOTE ?
                           "Note: " : "Appointment: ", item.text, TEXT_LEN))
                return NULL;
            if (!item.text[0])
                return "Enter a description";
        }
    }
    /* Accepting unchanged fields must preserve the previous undo slot.
     * Kind never changes in the editor. Compare values, avoiding padding. */
    if (at >= 0) {
        const entry_t *old = &book.items[at];
        if (!compare_date(&old->date, &item.date) && old->done == item.done &&
            old->priority == item.priority && !strcmp(old->time, item.time) &&
            !strcmp(old->text, item.text))
            return NULL;
    }
    if (!change_entry(&book, &undo, at, &item))
        return "Cannot store entry";
    view.date = item.date;
    show_view(mode, undo.new_pos);
    return NULL;
}

static int contains(const char *text, const char *word)
{
    int i;
    for (; *text; ++text) {
        for (i = 0; word[i] && toupper(text[i]) == toupper(word[i]); ++i)
            ;
        if (!word[i])
            return 1;
    }
    return 0;
}

static const char *search(int repeat)
{
    int i, at = current();
    char text[TEXT_LEN + 1];

    if (!repeat || !*query) {
        text[0] = 0;
        if (!edit_line("Find: ", text, TEXT_LEN) || !*text)
            return NULL;
        strcpy(query, text);
        at = -1;
    }
    for (i = 0; i < book.count; ++i) {
        if (++at == book.count)
            at = 0;
        if (contains(book.items[at].text, query)) {
            view.date = book.items[at].date;
            show_view(DAY, at);
            return "Found - G for next";
        }
    }
    return "No match";
}

/* Open at the first occupied date, so historical agendas are useful
 * even if the machine clock is unset. Y always returns to today. */
static const char *load(const char *name)
{
    const char *error = open_book(&book, name);
    if (error)
        return error;
    undo.valid = 0;
    query[0] = 0;
    if (book.count)
        view.date = book.items[0].date;
    show_view(MONTH, -1);
    return NULL;
}

static const char *file_command(int key)
{
    char name[NAME_LEN + 1];
    const char *error, *warning, *target = NULL;
    if (key == 'O') {
        if (book.dirty)
            return "Save changes before opening another agenda";
        name[0] = 0;
        if (!edit_line("Open .AGD: ", name, NAME_LEN) || !*name)
            return NULL;
        return load(name);
    }
    if (key != 'S' || !*active_name()) {
        name[0] = 0;
        if (!edit_line(key == 'E' ? "Export .TXT: " : "Save .AGD: ", name, NAME_LEN) || !*name)
            return NULL;
        target = name;
    }
    error = write_book(&book, target, key == 'E' ? &view.date : NULL, &warning);
    if (error)
        return error;
    if (key == 'E')
        return "Exported day";
    book.dirty = 0;
    /* Undo after save restores a version different from the one on disk. */
    undo.dirty = 1;
    return warning ? warning : "Saved";
}

static const char *command(int key)
{
    if (key == 'J')
        key = K_DOWN;
    if (key == 'K')
        key = K_UP;
    if (key >= K_UP && key <= K_PGDN) {
        navigate(key);
        return NULL;
    }
    switch (key) {
    case 'M': show_view(MONTH, current()); break;
    case 'D': show_view(DAY, current()); break;
    case 'V': show_view(TASKS, current()); break;
    case '\t': show_view((view.mode + 1) % 3, current()); break;
    case '/': case 'Y': return go_date(key == 'Y');
    case K_ENTER:
        if (view.mode == MONTH) {
            show_view(DAY, current());
            break;
        }
        return edit_entry(key);
    case APPT: case NOTE: case TASK: case 'X': case 'R': case ' ':
        return edit_entry(key);
    case 'Z':
        if (!undo.valid)
            return "Nothing to undo";
        if (undo.old_pos >= 0)
            view.date = undo.before.date;
        else
            view.date = book.items[undo.new_pos].date;
        undo_change(&book, &undo);
        show_view(DAY, undo.old_pos);
        return "Undone";
    case 'O': case 'S': case 'W': case 'E': return file_command(key);
    case 'F': case 'G': return search(key == 'G');
    case '?': show_help(); break;
    case K_IGNORE: case K_ESCAPE: break;
    default: return "Unknown command - ? for help";
    }
    return NULL;
}

int main(int argc, char **argv)
{
    const char *message = NULL;
    int key;
    rsvstk(4096);
    if (argc > 2) {
        puts("Usage: AGENDA [file.AGD]");
        return 1;
    }
    if (!read_today(&view.date)) {
        parse_date("1984-01-01", &view.date);
        message = "Clock unavailable - use / to select a date";
    }
    if (argc == 2) {
        message = load(argv[1]);
        if (message) {
            puts(message);
            return 1;
        }
    }
    screen_open();
    for (;;) {
        screen_draw(&book, &view, active_name(), message);
        key = read_key();
        if (key >= 'a' && key <= 'z')
            key = toupper(key);
        if (key == 'Q') {
            if (!book.dirty || confirm("Discard unsaved changes?"))
                break;
            message = NULL;
        } else
            message = command(key);
    }
    screen_close();
    return 0;
}
