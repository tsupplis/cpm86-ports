/* One date-ordered array serves the calendar, both lists and export.
 * Equal times and equal priorities retain insertion order. */
#include <stdio.h>
#include <string.h>
#include "entries.h"

int valid_entry(const entry_t *e)
{
    const char *s = e->text;
    if (!valid_date(&e->date) || !*s || strlen(s) > TEXT_LEN)
        return 0;
    for (; *s; ++s)
        if (*s < ' ' || *s > '~')
            return 0;
    if (e->kind == TASK)
        return e->priority >= '1' && e->priority <= '3' &&
               (e->done == 0 || e->done == 1);
    return e->kind == NOTE || (e->kind == APPT && valid_time(e->time));
}

static int compare_entry(const entry_t *a, const entry_t *b)
{
    int order = compare_date(&a->date, &b->date);
    if (order)
        return order;
    if (a->kind != b->kind)
        return a->kind - b->kind;
    if (a->kind == APPT)
        return strcmp(a->time, b->time);
    if (a->kind == TASK)
        return a->priority - b->priority;
    return 0;
}

/* Skip zero-length moves at the array limit. Keep all byte counts
 * below the 16-bit library limit, including a full book. */
static void splice_in(book_t *book, int at, const entry_t *item)
{
    entry_t *p = &book->items[at];
    if (at < book->count)
        memmove(p + 1, p, (book->count - at) * sizeof(entry_t));
    *p = *item;
    ++book->count;
}

static void splice_out(book_t *book, int at)
{
    entry_t *p = &book->items[at];
    --book->count;
    if (at < book->count)
        memmove(p, p + 1, (book->count - at) * sizeof(entry_t));
}

int insert_entry(book_t *book, const entry_t *item)
{
    int at = book->count;
    if (at == MAX_ENTRIES || !valid_entry(item))
        return -1;
    while (at && compare_entry(&book->items[at - 1], item) > 0)
        --at;
    splice_in(book, at, item);
    return at;
}

int change_entry(book_t *book, undo_t *u, int at, const entry_t *item)
{
    if (at < -1 || at >= book->count || (item && !valid_entry(item)))
        return 0;
    if (at < 0 && (!item || book->count == MAX_ENTRIES))
        return 0;

    u->dirty = book->dirty;
    u->valid = 1;
    u->old_pos = at;
    u->new_pos = -1;
    if (at >= 0)
        u->before = book->items[at];

    /* Text and completion edits must not reorder otherwise equal items. */
    if (at >= 0 && item && !compare_entry(&u->before, item)) {
        book->items[at] = *item;
        u->new_pos = at;
    } else {
        if (at >= 0)
            splice_out(book, at);
        if (item)
            u->new_pos = insert_entry(book, item);
    }
    book->dirty = 1;
    return 1;
}

int undo_change(book_t *book, undo_t *u)
{
    if (!u->valid)
        return 0;
    if (u->new_pos >= 0)
        splice_out(book, u->new_pos);
    if (u->old_pos >= 0)
        splice_in(book, u->old_pos, &u->before);
    book->dirty = u->dirty;
    u->valid = 0;
    return 1;
}

void entry_text(char *out, const entry_t *e)
{
    if (e->kind == APPT)
        sprintf(out, "%s   %s", e->time, e->text);
    else if (e->kind == TASK)
        sprintf(out, "[%c] P%c  %s", e->done ? 'X' : ' ', e->priority, e->text);
    else
        sprintf(out, "Note    %s", e->text);
}

void day_title(char *out, const date_t *date)
{
    char stamp[11];
    date_text(stamp, date);
    sprintf(out, "%s  %s", day_name(date), stamp);
}
