#ifndef DBUNK_NDXTREE_H
#define DBUNK_NDXTREE_H

/* Internal NDX page interface. All page and record numbers are one-based.
 * Root zero on disk marks an unfinished build. No host structs go to disk. */
#define NDX_WIDTH 100
#define NDX_INVALID (-18)
#define NDX_UNSUPPORTED (-19)
#define NDX_ABSENT (-20)
#define NDX_MISS (-21)
#define NDX_UNFINISHED (-22)
#define NDX_REPACK (-23)

typedef struct {
    int fd, width, stride, capacity, numeric;
    long root, pages;
    char field[11];
} ndxtree_t;

int tree_header(ndxtree_t *t);
int tree_begin(ndxtree_t *t);
int tree_publish(ndxtree_t *t, long count);
int tree_invalidate(ndxtree_t *t);
/* Insertions and replacements defer page writes. Flush before closing the
 * descriptor. Closing without a flush abandons the deferred pages. */
int tree_flush(ndxtree_t *t);
/* Insert a new highest record number. Use tree_replace for existing rows. */
int tree_insert(ndxtree_t *t, const char *key, long record);
/* NDX_REPACK requests a rebuild before a leaf would become empty. */
int tree_replace(ndxtree_t *t, const char *oldkey, const char *key, long rec);

/* Walk in key order. The visitor checks each record against its DBF row. */
typedef int (*ndx_visit_t)(void *, const char *, long);
/* Start at an inclusive bound, or at the end selected by direction when
 * bound is NULL. A nonzero visitor result stops traversal immediately. */
int tree_walk(ndxtree_t *t, const char *bound, int reverse,
              ndx_visit_t visit, void *context);
int tree_check(ndxtree_t *t, ndx_visit_t visit, void *context);
#endif
