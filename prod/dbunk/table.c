/* Work-area lifecycle, navigation, searches and edits. No command syntax or console I/O. */
#include <string.h>
#include "table.h"
#include "syntax.h"
#include "field.h"

/* Each name must identify exactly one column. Imported tables can
 * contain case variants even though CREATE rejects them. */
int table_open(table_t *t, const char *path)
{
    int i, j, rc = dbf_open(&t->db, path, 1);
    if (rc) return rc;
    for (i = 1; i < dbf_fields(t->db); ++i) {
        const char *name = dbf_field(t->db, i)->name;
        for (j = 0; j < i; ++j) {
            if (equal_word(name, dbf_field(t->db, j)->name)) {
                table_close(t);
                return DBF_FORMAT;
            }
        }
    }
    return DBF_OK;
}

int table_close(table_t *t)
{
    int rc = ndx_flush(&t->index, t->db);
    int closed = dbf_close(t->db);
    if (!rc) rc = closed;
    memset(t, 0, sizeof(*t));
    return rc;
}

int table_go(table_t *t, long pos)
{
    if (pos < 0 || pos >= dbf_count(t->db)) return NO_RECORD;
    t->pos = pos;
    return DBF_OK;
}

int table_order(table_t *t, int indexed)
{
    if (indexed && !t->index.path[0]) return NDX_ABSENT;
    t->index.ordered = indexed;
    return DBF_OK;
}

typedef struct {
    long remaining, selected;
} move_t;

static int step_row(void *context, dbf_t *db, long pos)
{
    move_t *move = context;
    (void)db;
    if (move->remaining) {
        --move->remaining;
        return DBF_OK;
    }
    move->selected = pos;
    return 1;
}

/* Commit the cursor only after traversal and descriptor close succeed. */
static int move_index(table_t *t, long start, long distance, int reverse)
{
    move_t move;
    int rc;
    move.remaining = distance;
    rc = ndx_walk(&t->index, t->db, start, reverse, step_row, &move);
    if (!rc) return NO_RECORD;
    if (rc != 1) return rc;
    t->pos = move.selected;
    return DBF_OK;
}

int table_edge(table_t *t, int bottom)
{
    if (t->index.ordered) return move_index(t, -1L, 0L, bottom);
    return table_go(t, bottom ? dbf_count(t->db) - 1 : 0L);
}

int table_skip(table_t *t, long offset)
{
    if (t->index.ordered) {
        long count = dbf_count(t->db);
        if (offset > count || offset < -count) return NO_RECORD;
        if (t->pos == count) {
            if (offset >= 0) return NO_RECORD;
            return move_index(t, -1L, -offset - 1, 1);
        }
        return move_index(t, t->pos, offset < 0 ? -offset : offset, offset < 0);
    }
    if (offset > dbf_count(t->db) - t->pos || offset < -t->pos)
        return NO_RECORD;
    return table_go(t, t->pos + offset);
}

typedef struct {
    long *rows;
    int used, limit;
} page_rows_t;

static int collect_row(void *context, dbf_t *db, long pos)
{
    page_rows_t *page = context;
    (void)db;
    page->rows[page->used++] = pos;
    return page->used == page->limit;
}

int table_page(table_t *t, int reverse, long *rows, int limit, int *count)
{
    page_rows_t page;
    long pos = t->pos;
    int rc;
    if (limit < 1 || pos >= dbf_count(t->db)) return NO_RECORD;
    page.rows = rows;
    page.used = 0;
    page.limit = limit;
    if (t->index.ordered) {
        rc = ndx_walk(&t->index, t->db, pos, reverse, collect_row, &page);
        if (rc && rc != 1) return rc;
    } else {
        while (pos >= 0 && pos < dbf_count(t->db) && page.used < limit) {
            rows[page.used++] = pos;
            pos += reverse ? -1 : 1;
        }
    }
    *count = page.used;
    return page.used ? DBF_OK : NO_RECORD;
}

static int current(table_t *t)
{
    if (t->pos >= dbf_count(t->db)) return NO_RECORD;
    return dbf_load(t->db, t->pos);
}

int table_show(table_t *t, visit_t visit)
{
    int rc = current(t);
    return rc ? rc : visit(t->db, t->pos);
}

/* APPEND BLANK and the form share the same index and DBF commit path.
 * Never publish a placeholder row while the user is still editing. */
int table_insert(table_t *t, const char **values)
{
    int i;
    long pos = dbf_count(t->db);
    int rc = ndx_prepare(&t->index, t->db, pos);
    if (rc) return rc;
    dbf_blank(t->db);
    if (values) {
        for (i = 0; i < dbf_fields(t->db); ++i) {
            if (!values[i]) continue;
            rc = dbf_put(t->db, i, values[i]);
            if (rc) return rc;
        }
    }
    rc = dbf_save(t->db, pos);
    if (!rc) t->pos = pos;
    return rc;
}

int table_append(table_t *t)
{
    return table_insert(t, NULL);
}

static int field_number(dbf_t *db, const char *name)
{
    int i;
    for (i = 0; i < dbf_fields(db); ++i)
        if (equal_word(dbf_field(db, i)->name, name)) return i;
    return BAD_FIELD;
}

int table_index(table_t *t, const char *field, const char *path)
{
    int i;
    if (!field) return ndx_attach(&t->index, t->db, path);
    i = field_number(t->db, field);
    if (i < 0) return i;
    return ndx_build(&t->index, t->db, i, path);
}

int table_seek(table_t *t, const char *value, visit_t visit)
{
    int rc = ndx_seek(&t->index, t->db, value, &t->pos);
    if (rc) return rc;
    /* ndx_seek has already loaded and verified the selected record. */
    return visit(t->db, t->pos);
}

int table_filter(table_t *t, const char *name, const char *value, filter_t *f)
{
    int i = field_number(t->db, name);
    if (i < 0) return i;
    f->field = i;
    return field_value(dbf_field(t->db, i), value, f->value) ? DBF_OK : BAD_VALUE;
}

/* Prepare the original key before changing the DBF buffer. A multi-field
 * edit has the same single record write as a one-field REPLACE. */
int table_update(table_t *t, const char **values)
{
    int i, rc;
    if (t->pos >= dbf_count(t->db)) return NO_RECORD;
    if (t->index.path[0] && values[t->index.field])
        rc = ndx_prepare(&t->index, t->db, t->pos);
    else
        rc = current(t);
    for (i = 0; !rc && i < dbf_fields(t->db); ++i)
        if (values[i]) rc = dbf_put(t->db, i, values[i]);
    return rc ? rc : dbf_save(t->db, t->pos);
}

int table_replace(table_t *t, const filter_t *entry)
{
    const char *values[128];
    memset(values, 0, sizeof(values));
    values[entry->field] = entry->value;
    return table_update(t, values);
}

int table_mark(table_t *t, int deleted)
{
    int rc = current(t);
    if (!rc) rc = dbf_delete(t->db, deleted);
    return rc ? rc : dbf_save(t->db, t->pos);
}

/* External tables may contain alternative numeric or logical spellings.
 * Compare at the declared scale, ignoring only the appropriate padding. */
static int matches(dbf_t *db, const filter_t *filter, int *yes)
{
    const dbf_field_t *f;
    char raw[256], normal[256], *s = raw;
    int n, rc;
    *yes = 1;
    if (!filter) return DBF_OK;
    f = dbf_field(db, filter->field);
    rc = field_read(db, filter->field, raw, sizeof(raw));
    if (rc) return rc;
    n = strlen(raw);
    while (n && raw[n-1] == ' ') raw[--n] = 0;
    if (f->type == 'N') while (*s == ' ') ++s;
    *yes = field_value(f, s, normal) && !strcmp(normal, filter->value);
    return DBF_OK;
}

static int scan(table_t *t, long pos, const filter_t *filter,
                visit_t visit, int first)
{
    int rc, yes;
    for (; pos < dbf_count(t->db); ++pos) {
        rc = dbf_load(t->db, pos);
        if (!rc) rc = matches(t->db, filter, &yes);
        if (rc) return rc;
        if (yes) {
            rc = visit(t->db, pos);
            if (rc) return rc;
            if (first) { t->pos = pos; return DBF_OK; }
        }
    }
    if (!first) return DBF_OK;
    t->pos = pos;
    return NOT_FOUND;
}

typedef struct {
    const filter_t *filter;
    visit_t visit;
} listing_t;

static int list_row(void *context, dbf_t *db, long pos)
{
    listing_t *list = context;
    int yes, rc = matches(db, list->filter, &yes);
    if (rc || !yes) return rc;
    return list->visit(db, pos);
}

int table_list(table_t *t, const filter_t *filter, visit_t visit)
{
    listing_t list;
    if (!t->index.ordered) return scan(t, 0L, filter, visit, 0);
    list.filter = filter;
    list.visit = visit;
    return ndx_walk(&t->index, t->db, -1L, 0, list_row, &list);
}

int table_locate(table_t *t, const filter_t *filter, visit_t visit)
{
    long pos = 0;
    if (filter) {
        t->search = *filter;
        t->searching = 1;
    } else {
        if (!t->searching) return NO_SEARCH;
        if (t->pos >= dbf_count(t->db)) return NOT_FOUND;
        pos = t->pos + 1;
    }
    return scan(t, pos, &t->search, visit, 1);
}
