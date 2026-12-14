#ifndef ENTRIES_H
#define ENTRIES_H

#include "calendar.h"

#define MAX_ENTRIES 200
#define TEXT_LEN 60
#define APPT 'A'
#define NOTE 'N'
#define TASK 'T'

typedef struct {
    date_t date;
    char kind, time[6], priority, done;
    char text[TEXT_LEN + 1];
} entry_t;

typedef struct {
    entry_t items[MAX_ENTRIES];
    int count, dirty;
} book_t;

/* A single edit can remove one entry and insert one at a new position.
 * A negative index means that half of the operation did not occur. */
typedef struct {
    entry_t before;
    int valid, old_pos, new_pos, dirty;
} undo_t;

int valid_entry(const entry_t *item);
int insert_entry(book_t *book, const entry_t *item);
/* Changes are atomic. Pass -1 to add, NULL to delete. replacement must
 * be independent of the book. Undo restores the original tie order. */
int change_entry(book_t *book, undo_t *undo, int index, const entry_t *replacement);
int undo_change(book_t *book, undo_t *undo);
void entry_text(char *out, const entry_t *item); /* TEXT_LEN + 9 bytes */
void day_title(char *out, const date_t *date);   /* 24 bytes */

#endif
