/* EDIT owns a private draft. Keep one field-width slot per value and
 * normalize changed fields before leaving them. Esc never writes a row. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "curses.h"
#include "screen.h"
#include "field.h"

#define ROWS 16
#define VALUE 24
#define WIDTH 53

typedef struct {
    char **text;
    const char **change;
    int field, pos, dirty, append, saved;
} draft_t;

static int load_draft(table_t *t, draft_t *d)
{
    int i, n, rc, count = dbf_fields(t->db);
    int size = 2 * count * sizeof(char *);
    char *slot;
    if (d->append) dbf_blank(t->db);
    else {
        if (t->pos >= dbf_count(t->db)) return NO_RECORD;
        rc = dbf_load(t->db, t->pos);
        if (rc) return rc;
    }
    /* DBF limits the packed row to 4000 bytes and the schema to 128
     * fields. Both pointer arrays and all strings fit one allocation. */
    for (i = 0; i < count; ++i) size += dbf_field(t->db, i)->width + 1;
    d->text = calloc(1, size);
    if (!d->text) return DBF_MEMORY;
    d->change = (const char **)(d->text + count);
    slot = (char *)(d->change + count);
    for (i = 0; i < count; ++i) {
        const dbf_field_t *f = dbf_field(t->db, i);
        d->text[i] = slot;
        rc = field_read(t->db, i, slot, f->width + 1);
        if (rc) return rc;
        n = strlen(slot);
        while (n && slot[n-1] == ' ') slot[--n] = 0;
        if (f->type == 'N') {
            while (*slot == ' ') ++slot;
            memmove(d->text[i], slot, strlen(slot) + 1);
        }
        slot = d->text[i] + f->width + 1;
    }
    return DBF_OK;
}

static void paint(table_t *t, draft_t *d)
{
    int i, y, top = d->field / ROWS * ROWS;
    char title[80];
    erase();
    box(stdscr, (chtype)0, (chtype)0);
    sprintf(title, " DBUNK   %-8s  %s", d->append ? "APPEND" : "EDIT", t->name);
    mvaddstr(1, 1, title);
    if (d->append) sprintf(title, "New record %ld", dbf_count(t->db) + 1);
    else sprintf(title, "Record %ld of %ld%s", t->pos + 1, dbf_count(t->db),
            dbf_deleted(t->db) ? "  Deleted" : "");
    mvaddstr(1, 78 - strlen(title), title);
    mvaddstr(2, 3, "Field       Type     Value");
    mvhline(3, 1, ACS_HLINE, 78);
    for (i = top; i < dbf_fields(t->db) && i < top + ROWS; ++i) {
        const dbf_field_t *f = dbf_field(t->db, i);
        int start = 0;
        y = 4 + i - top;
        if (d->change[i]) mvaddch(y, 1, (chtype)'*');
        mvaddstr(y, 3, f->name);
        sprintf(title, "%c %d", f->type, (int)f->width);
        mvaddstr(y, 15, title);
        if (i == d->field) {
            attron(A_REVERSE);
            mvhline(y, VALUE, (chtype)' ', WIDTH);
            if (d->pos >= WIDTH) start = d->pos - WIDTH + 1;
        }
        mvaddnstr(y, VALUE, d->text[i] + start, WIDTH);
        attroff(A_REVERSE);
    }
    mvhline(20, 1, ACS_HLINE, 78);
    mvaddstr(22, 2, "Up/Down Field   Left/Right Move   Ctrl-U Clear   Ctrl-W Save   Esc Cancel");
}

static int edit_row(table_t *t, draft_t *d)
{
    char normalized[256], info[80];
    int key, i, step, count = dbf_fields(t->db);
    int invalid = 0;
    for (;;) {
        i = d->field;
        paint(t, d);
        sprintf(info, "Field %d of %d     %s", i + 1, count,
                invalid ? "Invalid value" : d->dirty ? "* Unsaved changes" : "");
        mvaddstr(21, 2, info);
        move(4 + i % ROWS, VALUE + (d->pos < WIDTH ? d->pos : WIDTH - 1));
        refresh();
        key = getch();
        if (key == 27 || key == ERR) return DBF_OK;
        step = 0;
        if (key == KEY_UP) step = -1;
        if (key == KEY_DOWN || key == '\t' || key == '\r' ||
            key == '\n' || key == KEY_ENTER) step = 1;
        if (!step && key != 23) {
            if (screen_key(d->text[i], dbf_field(t->db, i)->width + 1,
                           &d->pos, key)) {
                d->change[i] = d->text[i];
                d->dirty = 1;
                invalid = 0;
            }
            continue;
        }
        if (d->change[i]) {
            invalid = !field_value(dbf_field(t->db, i), d->text[i], normalized);
            if (invalid) continue;
            strcpy(d->text[i], normalized);
        }
        if (key == 23) {
            if (!d->append) return d->dirty ? table_update(t, d->change) : DBF_OK;
            d->saved = 1;
            return table_insert(t, d->change);
        }
        d->field = (i + step + count) % count;
        d->pos = strlen(d->text[d->field]);
    }
}

/* Both the dot prompt and BROWSE can own the calling screen. */
static int form(table_t *t, int field, int append)
{
    draft_t draft;
    int rc, cursor;
    bool scroll;
    do {
        memset(&draft, 0, sizeof(draft));
        draft.append = append;
        rc = load_draft(t, &draft);
        if (!rc) {
            draft.field = field;
            draft.pos = strlen(draft.text[field]);
            scroll = is_scrollok(stdscr);
            scrollok(stdscr, (bool)FALSE);
            cursor = curs_set(1);
            rc = edit_row(t, &draft);
            erase();
            curs_set(cursor);
            scrollok(stdscr, scroll);
        }
        if (draft.text) free(draft.text);
    } while (!rc && draft.saved);
    return rc;
}

int screen_edit(table_t *t, int field)
{
    return form(t, field, 0);
}

int screen_append(table_t *t)
{
    return form(t, 0, 1);
}
