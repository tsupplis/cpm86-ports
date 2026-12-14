#ifndef DBUNK_TABLE_H
#define DBUNK_TABLE_H

#include "ndx.h"

typedef struct {
    int field;
    char value[256];
} filter_t;

/* One active work area. pos is zero-based; count is the EOF position.
 * The DBF row buffer is scratch, never the source of cursor position. */
typedef struct {
    dbf_t *db;
    char name[16];
    long pos;
    int searching;
    filter_t search;
    ndx_t index;
} table_t;

#define NO_RECORD (-10)
#define NOT_FOUND (-11)
#define NO_SEARCH (-12)
#define BAD_FIELD (-13)
#define BAD_VALUE (-14)

/* A scan callback sees the row already loaded; return DBF_OK to continue. */
typedef int (*visit_t)(dbf_t *, long);
int table_open(table_t *t, const char *path);
int table_close(table_t *t);
int table_go(table_t *t, long pos);
int table_order(table_t *t, int indexed);
int table_edge(table_t *t, int bottom);
int table_skip(table_t *t, long offset);
/* Return physical row numbers starting at the cursor in traversal order. */
int table_page(table_t *t, int reverse, long *rows, int limit, int *count);
int table_show(table_t *t, visit_t visit);
/* A named field builds an index. A path alone attaches an existing one.
 * Passing neither flushes and detaches the current index. */
int table_index(table_t *t, const char *field, const char *path);
int table_seek(table_t *t, const char *value, visit_t visit);
int table_append(table_t *t);
int table_insert(table_t *t, const char **values);
/* One normalized value per column, NULL for an untouched field. */
int table_update(table_t *t, const char **values);
int table_replace(table_t *t, const filter_t *entry);
int table_mark(table_t *t, int deleted);
int table_filter(table_t *t, const char *name, const char *value, filter_t *out);
int table_list(table_t *t, const filter_t *filter, visit_t visit);
int table_locate(table_t *t, const filter_t *filter, visit_t visit);

#endif
