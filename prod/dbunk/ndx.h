#ifndef DBUNK_NDX_H
#define DBUNK_NDX_H

#include "dbf.h"
#include "ndxtree.h"

/* One optional index belongs to the work area. No descriptor stays open
 * between commands. An empty path means detached. */
typedef struct {
    char path[16];
    int field, state, ordered;
    long pending;
    char oldkey[NDX_WIDTH];
    ndxtree_t tree;
} ndx_t;

/* Validate before switching. A NULL path flushes and detaches the index. */
int ndx_attach(ndx_t *idx, dbf_t *db, const char *path);
/* Create or rebuild from the DBF and attach the resulting index. */
int ndx_build(ndx_t *idx, dbf_t *db, int field, const char *path);
int ndx_flush(ndx_t *idx, dbf_t *db);
/* Prepare a key edit or an append at dbf_count. On an edit the target
 * row is loaded for the caller. Repeated edits retain the original key. */
int ndx_prepare(ndx_t *idx, dbf_t *db, long pos);
/* A hit loads and selects the first duplicate. A miss sets pos to the DBF count. */
int ndx_seek(ndx_t *idx, dbf_t *db, const char *value, long *pos);
/* Walk from the start or from an existing physical row, inclusive.
 * A negative start selects the first or last key. The visitor sees the
 * loaded row and its zero-based DBF position. */
typedef int (*ndx_row_t)(void *, dbf_t *, long);
int ndx_walk(ndx_t *idx, dbf_t *db, long start, int reverse,
             ndx_row_t visit, void *context);
#endif
