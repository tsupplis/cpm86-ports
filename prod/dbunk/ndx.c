/* Bind a single-field NDX to the current DBF. This layer
 * translates between zero-based DBF positions and one-based NDX records.
 * The page module knows nothing about DBF or command syntax. */
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include "ndx.h"
#include "syntax.h"
#include "ndxkey.h"

/* A zero-initialised work area is clean. Only one record is deferred.
 * REBUILD also covers a partial page write that cannot safely be replayed. */
enum { CLEAN, APPENDING, REPLACING, REBUILD };

typedef struct {
    dbf_t *db;
    int field;
    long seen;
} check_t;

static int finish(ndxtree_t *t, int rc)
{
    if (close(t->fd) < 0 && !rc) rc = DBF_IO;
    t->fd = -1;
    return rc;
}

static int compatible(const dbf_field_t *f, const ndxtree_t *t)
{
    if (t->numeric) return f->type == 'N' || f->type == 'D';
    return f->type == 'C' && f->width == t->width;
}

/* Confirm the DBF row before exposing its position. Preserve the exact
 * DBF value as well as its (potentially rounded) on-disk key. */
static int verify_key(dbf_t *db, int field, const char *key, long rec,
                      char *canonical)
{
    const dbf_field_t *f = dbf_field(db, field);
    char actual[NDX_WIDTH];
    int rc;
    if (rec < 1 || rec > dbf_count(db)) return NDX_INVALID;
    rc = dbf_load(db, rec - 1);
    if (!rc) rc = key_record(db, field, actual, canonical);
    if (rc) return rc;
    if (memcmp(key, actual, f->type == 'C' ? f->width : 8)) return NDX_INVALID;
    return DBF_OK;
}

static int verify_row(void *context, const char *stored, long rec)
{
    check_t *c = context;
    char value[NDX_WIDTH + 1];
    int rc = verify_key(c->db, c->field, stored, rec, value);
    if (!rc) ++c->seen;
    return rc;
}

/* Ordered keys, unique (key, record) pairs and a match to every referenced
 * row let a single count prove coverage without a bitmap of the DBF. */
static int check_table(ndx_t *idx, dbf_t *db)
{
    check_t c;
    int i, rc;
    for (i = 0; i < dbf_fields(db); ++i) {
        const dbf_field_t *f = dbf_field(db, i);
        if (!equal_word(f->name, idx->tree.field)) continue;
        if (!compatible(f, &idx->tree))
            return NDX_UNSUPPORTED;
        idx->field = i;
        c.db = db;
        c.field = i;
        c.seen = 0;
        rc = tree_check(&idx->tree, verify_row, &c);
        if (!rc && c.seen != dbf_count(db)) return NDX_INVALID;
        return rc;
    }
    return NDX_UNSUPPORTED;
}

int ndx_attach(ndx_t *idx, dbf_t *db, const char *path)
{
    ndx_t next;
    ndxtree_t *t = &next.tree;
    int rc = ndx_flush(idx, db);
    if (rc) return rc;
    if (!path) {
        memset(idx, 0, sizeof(*idx));
        return DBF_OK;
    }
    memset(&next, 0, sizeof(next));
    t->fd = open(path, O_RDONLY);
    if (t->fd < 0) return DBF_IO;
    rc = tree_header(t);
    if (!rc) rc = check_table(&next, db);
    rc = finish(t, rc);
    if (!rc) {
        strcpy(next.path, path);
        *idx = next;
    }
    return rc;
}

/* Opening by name again can reach a different file on removable media.
 * Validate the descriptor we will actually use. During a rebuild only a
 * matching, unpublished header may receive pages or a new root. */
static int reopen(ndx_t *idx, int mode, int unfinished)
{
    ndxtree_t *t = &idx->tree;
    ndxtree_t disk;
    int rc;
    t->fd = open(idx->path, mode);
    if (t->fd < 0) return DBF_IO;
    disk.fd = t->fd;
    rc = tree_header(&disk);
    if (rc == DBF_IO) return finish(t, rc);
    if (rc != (unfinished ? NDX_UNFINISHED : DBF_OK) ||
        disk.numeric != t->numeric || disk.width != t->width || !equal_word(disk.field, t->field) ||
        (!unfinished && (disk.root != t->root || disk.pages != t->pages ||
                         disk.capacity != t->capacity)))
        return finish(t, NDX_INVALID);
    return DBF_OK;
}

/* Keep the index unpublished from before the DBF write until the
 * updated pages have been closed. APPEND BLANK followed by REPLACE on
 * that row therefore inserts just its final key, even across many edits. */
int ndx_prepare(ndx_t *idx, dbf_t *db, long pos)
{
    char value[NDX_WIDTH + 1];
    ndxtree_t *t = &idx->tree;
    int rc, append = pos == dbf_count(db);
    if (!idx->path[0]) return DBF_OK;
    if (idx->state == REBUILD || (idx->state != CLEAN && idx->pending != pos)) {
        rc = ndx_flush(idx, db);
        if (rc) return rc;
    }
    if (!append) {
        rc = dbf_load(db, pos);
        if (rc) return rc;
    }
    if (idx->state != CLEAN) return DBF_OK;
    if (!append) {
        rc = key_record(db, idx->field, idx->oldkey, value);
        if (rc) return rc;
    }
    rc = reopen(idx, O_RDWR, 0);
    if (rc) return rc;
    rc = finish(t, tree_invalidate(t));
    if (rc) return rc;
    idx->pending = pos;
    idx->state = append ? APPENDING : REPLACING;
    return DBF_OK;
}

/* Closing the page writer before publishing the root prevents an
 * incomplete update from being mistaken for a usable index. */
static int publish(ndx_t *idx, long count, int rc)
{
    ndxtree_t *t = &idx->tree;
    if (!rc) rc = tree_flush(t);
    rc = finish(t, rc);
    if (rc) return rc;
    rc = reopen(idx, O_RDWR, 1);
    if (rc) return rc;
    rc = finish(t, tree_publish(t, count));
    if (!rc) idx->state = CLEAN;
    return rc;
}

/* Initial creation and recovery both use the DBF as the source of truth. */
static int rebuild(ndx_t *idx, dbf_t *db)
{
    ndxtree_t *t = &idx->tree;
    long i, count;
    char key[NDX_WIDTH], value[NDX_WIDTH + 1];
    int rc;
    rc = tree_begin(t);
    count = dbf_count(db);
    for (i = 0; !rc && i < count; ++i) {
        rc = dbf_load(db, i);
        if (!rc) rc = key_record(db, idx->field, key, value);
        if (!rc) rc = tree_insert(t, key, i + 1);
    }
    return publish(idx, count, rc);
}

int ndx_flush(ndx_t *idx, dbf_t *db)
{
    ndxtree_t *t = &idx->tree;
    char key[NDX_WIDTH], value[NDX_WIDTH + 1];
    long count;
    int rc, state = idx->state;
    if (state == CLEAN) return DBF_OK;
    count = dbf_count(db);
    rc = reopen(idx, O_RDWR, 1);
    if (rc) return rc;
    if (state == REBUILD) return rebuild(idx, db);

    /* From here on a failed write may have moved part of the tree.
     * Retry by rebuilding, never by applying the same delta twice. */
    idx->state = REBUILD;
    if (state == APPENDING && idx->pending == count)
        return publish(idx, count, DBF_OK);
    rc = dbf_load(db, idx->pending);
    if (!rc) rc = key_record(db, idx->field, key, value);
    if (!rc) {
        if (state == APPENDING)
            rc = tree_insert(t, key, idx->pending + 1);
        else
            rc = tree_replace(t, idx->oldkey, key, idx->pending + 1);
    }
    if (rc == NDX_REPACK) return rebuild(idx, db);
    return publish(idx, count, rc);
}

int ndx_build(ndx_t *idx, dbf_t *db, int field, const char *path)
{
    ndx_t next;
    ndxtree_t *t = &next.tree;
    const dbf_field_t *f = dbf_field(db, field);
    int rc;
    if (f->type == 'L' || f->width > NDX_WIDTH) return NDX_UNSUPPORTED;
    rc = ndx_flush(idx, db);
    if (rc) return rc;
    memset(&next, 0, sizeof(next));
    t->fd = open(path, O_RDWR | O_CREAT | O_EXCL, 0666);
    if (t->fd < 0) {
        /* Rebuild only a recognised index of this field. Never truncate
         * an unrelated file passed as the destination by mistake. */
        t->fd = open(path, O_RDWR);
        if (t->fd < 0) return DBF_IO;
        rc = tree_header(t);
        if (rc == NDX_UNFINISHED) rc = DBF_OK;
        if (!rc && (!equal_word(f->name, t->field) || !compatible(f, t)))
            rc = NDX_UNSUPPORTED;
        if (rc) return finish(t, rc);
    }
    t->numeric = f->type != 'C';
    t->width = t->numeric ? 8 : f->width;
    strcpy(t->field, f->name);
    next.field = field;
    next.state = REBUILD;
    strcpy(next.path, path);
    /* Once rebuilding starts the destination may be incomplete on error.
     * Retain its identity so SEEK or CLOSE can retry from the DBF. */
    *idx = next;
    return rebuild(idx, db);
}

/* A seek and an ordered scan share the same bounded traversal. For SKIP
 * the bound locates the duplicate group and start selects the exact row. */
typedef struct {
    ndx_t *idx;
    dbf_t *db;
    long start;
    const char *bound, *literal;
    ndx_row_t visit;
    void *context;
    long found;
} walk_t;

#define HIT 1

static int walk_row(void *context, const char *key, long rec)
{
    walk_t *w = context;
    char actual[NDX_WIDTH + 1];
    int rc;
    if (w->bound && memcmp(key, w->bound, w->idx->tree.width))
        return w->literal ? NDX_MISS : NDX_INVALID;
    if (w->start >= 0 && rec != w->start + 1) return DBF_OK;
    rc = verify_key(w->db, w->idx->field, key, rec, actual);
    if (rc) return rc;
    if (w->literal) {
        /* Blank and zero share a key. Large decimals may also collide. */
        if (strcmp(actual, w->literal)) return DBF_OK;
        w->found = rec - 1;
        return HIT;
    }
    w->bound = NULL;
    w->start = -1;
    return w->visit(w->context, w->db, rec - 1);
}

static int traverse(walk_t *w, int reverse)
{
    ndxtree_t *t = &w->idx->tree;
    int rc = reopen(w->idx, O_RDONLY, 0);
    if (rc) return rc;
    rc = tree_walk(t, w->bound, reverse, walk_row, w);
    if (close(t->fd) < 0) rc = DBF_IO;
    t->fd = -1;
    if (!rc && w->start >= 0) return NDX_INVALID;
    return rc;
}

int ndx_seek(ndx_t *idx, dbf_t *db, const char *value, long *pos)
{
    walk_t w;
    char key[NDX_WIDTH], literal[NDX_WIDTH + 1];
    int rc;
    if (!idx->path[0]) return NDX_ABSENT;
    rc = key_literal(dbf_field(db, idx->field), value, key, literal);
    if (!rc) rc = ndx_flush(idx, db);
    if (rc) return rc;
    w.idx = idx;
    w.db = db;
    w.start = -1;
    w.bound = key;
    w.literal = literal;
    rc = traverse(&w, 0);
    if (rc == HIT) {
        *pos = w.found;
        return DBF_OK;
    }
    if (rc && rc != NDX_MISS) return rc;
    *pos = dbf_count(db);
    return NDX_MISS;
}

int ndx_walk(ndx_t *idx, dbf_t *db, long start, int reverse,
             ndx_row_t visit, void *context)
{
    walk_t w;
    char key[NDX_WIDTH], value[NDX_WIDTH + 1];
    int rc = ndx_flush(idx, db);
    if (rc) return rc;
    w.idx = idx;
    w.db = db;
    w.start = start;
    w.bound = NULL;
    w.literal = NULL;
    w.visit = visit;
    w.context = context;
    if (start >= 0) {
        rc = dbf_load(db, start);
        if (!rc) rc = key_record(db, idx->field, key, value);
        if (rc) return rc;
        w.bound = key;
    }
    return traverse(&w, reverse);
}
