/* A page contains physical record numbers in the selected traversal
 * order. A cursor move inside the page only changes the highlight. */
#include <stdio.h>
#include <string.h>
#include "curses.h"
#include "field.h"
#include "screen.h"

#define ROWS 16
#define FIRST 4
#define DATA_COL 10
#define RIGHT 79

typedef struct {
    long row[ROWS];
    int count, selected, left, field;
} page_t;

static int column_width(const dbf_field_t *f)
{
    int width = f->width;
    if (width < (int)strlen(f->name)) width = strlen(f->name);
    if (width < 4) width = 4;
    return width > 28 ? 28 : width;
}

/* Return the first field beyond the viewport. */
static int layout(dbf_t *db, int left)
{
    int i, x = DATA_COL;
    for (i = left; i < dbf_fields(db); ++i) {
        x += column_width(dbf_field(db, i)) + 2;
        if (x > RIGHT + 1) break;
    }
    return i;
}

static void label(int y, int x, const char *s, int width, int right)
{
    int n = strlen(s);
    if (right && n < width) x += width - n;
    mvaddnstr(y, x, s, width);
    if (n > width) mvaddch(y, x + width - 1, (chtype)'>');
}

static int draw_row(table_t *t, page_t *p, int row)
{
    int i, n, x = DATA_COL, y = FIRST + row;
    int end = layout(t->db, p->left);
    int rc = dbf_load(t->db, p->row[row]);
    char text[256];
    if (rc) return rc;
    if (row == p->selected) attron(A_REVERSE);
    mvhline(y, 1, (chtype)' ', 78);
    sprintf(text, "%ld", p->row[row] + 1);
    label(y, 1, text, 7, 1);
    if (dbf_deleted(t->db)) mvaddch(y, 8, (chtype)'*');
    for (i = p->left; i < end; ++i) {
        const dbf_field_t *f = dbf_field(t->db, i);
        int width = column_width(f);
        rc = field_read(t->db, i, text, sizeof(text));
        if (rc) break;
        n = strlen(text);
        while (n && text[n-1] == ' ') text[--n] = 0;
        label(y, x, text, width, f->type == 'N');
        x += width + 2;
    }
    attroff(A_REVERSE);
    return rc;
}

static void status(table_t *t, page_t *p)
{
    const dbf_field_t *f = dbf_field(t->db, p->field);
    char text[80];
    sprintf(text, " Record %ld of %ld    Field %d of %d    %s  %c(%d)",
            t->pos + 1, dbf_count(t->db), p->field + 1, dbf_fields(t->db),
            f->name, f->type, (int)f->width);
    mvhline(21, 1, (chtype)' ', 78);
    mvaddstr(21, 1, text);
}

static void headings(table_t *t, page_t *p)
{
    int i, x = DATA_COL, end = layout(t->db, p->left);
    for (i = p->left; i < end; ++i) {
        const dbf_field_t *f = dbf_field(t->db, i);
        int width = column_width(f);
        if (i == p->field) attron(A_REVERSE);
        mvhline(2, x, (chtype)' ', width);
        label(2, x, f->name, width, f->type == 'N');
        attroff(A_REVERSE);
        x += width + 2;
    }
}

static int paint(table_t *t, page_t *p)
{
    int i, rc;
    char title[80];
    erase();
    box(stdscr, (chtype)0, (chtype)0);
    sprintf(title, " DBUNK   BROWSE    %s", t->name);
    mvaddstr(1, 1, title);
    sprintf(title, "Order  %s", t->index.ordered ? t->index.tree.field : "Natural");
    mvaddstr(1, 78 - strlen(title), title);
    mvaddstr(2, 2, "Record");
    headings(t, p);
    mvhline(3, 1, ACS_HLINE, 78);
    mvhline(20, 1, ACS_HLINE, 78);
    for (i = 0; i < p->count; ++i) {
        rc = draw_row(t, p, i);
        if (rc) return rc;
    }
    status(t, p);
    mvaddstr(22, 2, "Arrows Move   PgUp/PgDn Page   Home/End First/Last   Enter Edit   Esc Return");
    return DBF_OK;
}

/* Reverse traversal places the requested row at the bottom. Reverse
 * only the small array of record numbers, never the DBF itself. */
static int fill(table_t *t, page_t *p, int reverse)
{
    long tmp;
    int i, j, rc;
    rc = table_page(t, reverse, p->row, ROWS, &p->count);
    if (rc) return rc;
    if (reverse) {
        for (i = 0, j = p->count - 1; i < j; ++i, --j) {
            tmp = p->row[i];
            p->row[i] = p->row[j];
            p->row[j] = tmp;
        }
    }
    p->selected = reverse ? p->count - 1 : 0;
    return paint(t, p);
}

static int navigate(table_t *t, page_t *p, int key)
{
    int previous = p->selected, left = p->left, rc, step;
    long saved;
    if (key == '\n' || key == '\r' || key == KEY_ENTER) {
        rc = screen_edit(t, p->field);
        if (rc) return rc;
        /* An edited key may have moved the record to a different page. */
        return t->index.ordered ? fill(t, p, 0) : paint(t, p);
    }
    if (key == KEY_LEFT || key == KEY_RIGHT) {
        step = key == KEY_LEFT ? -1 : 1;
        if (p->field + step < 0 || p->field + step >= dbf_fields(t->db))
            return DBF_OK;
        p->field += step;
        if (p->field < p->left) p->left = p->field;
        while (p->field >= layout(t->db, p->left)) ++p->left;
        if (p->left != left) return paint(t, p);
        headings(t, p);
        status(t, p);
        return DBF_OK;
    }
    if (key == KEY_HOME || key == KEY_END) {
        rc = table_edge(t, key == KEY_END);
        return rc ? rc : fill(t, p, key == KEY_END);
    }
    if (key != KEY_UP && key != KEY_DOWN && key != KEY_PPAGE && key != KEY_NPAGE)
        return DBF_OK;
    step = key == KEY_UP || key == KEY_PPAGE ? -1 : 1;
    if (key == KEY_PPAGE || key == KEY_NPAGE) {
        p->selected = step < 0 ? 0 : p->count - 1;
    }
    if (p->selected + step < 0 || p->selected + step >= p->count) {
        saved = t->pos;
        t->pos = p->row[p->selected];
        rc = table_skip(t, (long)step);
        if (!rc) return fill(t, p, step < 0);
        if (rc != NO_RECORD) { t->pos = saved; return rc; }
    } else {
        p->selected += step;
    }
    t->pos = p->row[p->selected];
    if (previous == p->selected) return DBF_OK;
    rc = draw_row(t, p, previous);
    if (!rc) rc = draw_row(t, p, p->selected);
    status(t, p);
    return rc;
}

int screen_browse(table_t *t)
{
    page_t page;
    int key, rc;
    if (!dbf_count(t->db)) return NO_RECORD;
    if (t->pos == dbf_count(t->db)) {
        rc = table_edge(t, 0);
        if (rc) return rc;
    }
    memset(&page, 0, sizeof(page));
    scrollok(stdscr, (bool)FALSE);
    curs_set(0);
    rc = fill(t, &page, 0);
    while (!rc) {
        refresh();
        key = getch();
        if (key == 27 || key == 'q' || key == 'Q' || key == ERR) break;
        rc = navigate(t, &page, key);
    }
    erase();
    curs_set(1);
    scrollok(stdscr, (bool)TRUE);
    return rc;
}
