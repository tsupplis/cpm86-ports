#ifndef SCREEN_H
#define SCREEN_H

#include "entries.h"

#define INPUT_ROW 23
#define PAGE_ROWS 18
enum { MONTH, DAY, TASKS };

/* The controller owns the projection. List positions map to book indices,
 * never to copies of entries. Month mode previews the same list as Day. */
typedef struct {
    date_t date;
    int mode, rows[MAX_ENTRIES], count, selected;
} view_t;

void screen_open(void);
void screen_close(void);
void screen_draw(const book_t *book, const view_t *view, const char *name,
                 const char *message);
void show_help(void);

/* Scratch buffer holds capacity + 1 bytes. Esc cancels the entire prompt. */
int edit_line(const char *label, char *text, int capacity);
int confirm(const char *question);

#endif
