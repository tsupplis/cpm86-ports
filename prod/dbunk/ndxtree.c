/* dBASE III NDX pages. Branch keys are upper bounds for their left
 * children. Only leaves store record numbers. Equal keys are inserted
 * on the right and searched on the left, preserving physical row order. */
#include <string.h>
#include <unistd.h>
#include "dbf.h"
#include "ndxtree.h"

#define PAGE 512
#define LAST_PAGE (2147483647L / PAGE - 1)
#define DEPTH 32
typedef unsigned char byte;
typedef struct {
    long page;
    int slot;
} step_t;

/* The shell owns one operation at a time. Shared scratch keeps 512-byte
 * pages off the 8086 stack. The extra slot holds one insertion until split. */
static byte block[PAGE + NDX_WIDTH + 12], sibling[PAGE];

/* Tree pages of the open descriptor, with normalized keys. A build descends
 * from the root for each record, and each page is four floppy records. The
 * header page never enters the cache, so its write order stays explicit. */
#define FRAMES 4
typedef struct {
    long page; /* zero marks a free frame */
    int dirty;
    unsigned used;
    byte data[PAGE];
} frame_t;
static frame_t frames[FRAMES];
static unsigned touches;

static long number(const byte *p)
{
    if (p[3] & 128) return -1;
    return p[0] + 256L * p[1] + 65536L * p[2] + 16777216L * p[3];
}

static void putlong(byte *p, long value)
{
    int i;
    for (i = 0; i < 4; ++i) {
        p[i] = (byte)value;
        value >>= 8;
    }
}

static int pageio(int fd, long pg, byte *buf, int writing)
{
    long offset;
    int n;
    if (pg < 0 || pg > LAST_PAGE) return NDX_INVALID;
    offset = pg * PAGE;
    if (lseek(fd, offset, 0) != offset) return DBF_IO;
    n = writing ? write(fd, buf, PAGE) : read(fd, buf, PAGE);
    if (n == PAGE) return DBF_OK;
    return writing || n < 0 ? DBF_IO : NDX_INVALID;
}

/* Descriptors are reused, so every opening must start with no pages. */
static void forget(void)
{
    int i;
    for (i = 0; i < FRAMES; ++i) frames[i].page = frames[i].dirty = 0;
}

static int writeback(int fd, frame_t *f)
{
    int rc;
    if (!f->dirty) return DBF_OK;
    rc = pageio(fd, f->page, f->data, 1);
    if (!rc) f->dirty = 0;
    return rc;
}

static frame_t *cached(long page)
{
    int i;
    for (i = 0; i < FRAMES; ++i)
        if (frames[i].page == page) {
            frames[i].used = ++touches;
            return &frames[i];
        }
    return NULL;
}

/* Reuse the frame idle for longest. The unsigned age survives a wrap. */
static int assign(int fd, long page, frame_t **out)
{
    int i, rc;
    frame_t *f = frames;
    for (i = 0; i < FRAMES && f->page; ++i)
        if (!frames[i].page || touches - frames[i].used > touches - f->used)
            f = &frames[i];
    rc = writeback(fd, f);
    if (rc) return rc;
    f->page = page;
    f->used = ++touches;
    *out = f;
    return DBF_OK;
}

static int store(ndxtree_t *t, long page, const byte *data)
{
    frame_t *f = cached(page);
    int rc;
    if (!f) {
        rc = assign(t->fd, page, &f);
        if (rc) return rc;
    }
    memcpy(f->data, data, PAGE);
    f->dirty = 1;
    return DBF_OK;
}

int tree_flush(ndxtree_t *t)
{
    int i, rc;
    for (i = 0; i < FRAMES; ++i) {
        rc = writeback(t->fd, &frames[i]);
        if (rc) return rc;
    }
    return DBF_OK;
}

static int sameword(const byte *p, int value)
{
    return p[0] == (value & 255) && p[1] == (value >> 8);
}

int tree_header(ndxtree_t *t)
{
    int i, rc;
    forget();
    rc = pageio(t->fd, 0L, block, 0);
    if (rc) return rc;
    t->width = block[12];
    t->numeric = sameword(block + 16, 1);
    if ((t->numeric ? t->width != 8 : !sameword(block + 16, 0)) ||
        block[23] || block[13] ||
        !t->width || t->width > NDX_WIDTH) return NDX_UNSUPPORTED;
    t->stride = (t->width + 11) & ~3;
    t->capacity = block[14];
    if (!sameword(block + 18, t->stride) || block[15] || t->capacity < 2 ||
        t->capacity > (PAGE - 8) / t->stride) return NDX_INVALID;
    for (i = 0; i <= 10 && block[24 + i]; ++i) {
        if (i == 10) return NDX_UNSUPPORTED;
        t->field[i] = block[24 + i];
    }
    t->field[i] = 0;
    if (!i) return NDX_INVALID;
    t->root = number(block);
    t->pages = number(block + 4);
    if (!t->root) return NDX_UNFINISHED;
    if (t->root < 1 || t->pages <= t->root) return NDX_INVALID;
    /* Check physical extent by reading its last page. Aztec can keep EOF
     * set after a seek to end, even after repositioning to the root. */
    return pageio(t->fd, t->pages - 1, block, 0);
}

static int header(ndxtree_t *t, long root, long keycount)
{
    memset(block, 0, PAGE);
    putlong(block, root);
    putlong(block + 4, t->pages);
    putlong(block + 8, keycount);
    block[12] = t->width;
    block[14] = t->capacity;
    block[16] = t->numeric;
    block[18] = t->stride;
    strcpy((char *)block + 24, t->field);
    return pageio(t->fd, 0L, block, 1);
}

int tree_invalidate(ndxtree_t *t)
{
    return header(t, 0L, 0L);
}

/* xBase readers that use the header key count expect one plus the
 * number of records. Others leave this field reserved on input. */
int tree_publish(ndxtree_t *t, long count)
{
    return header(t, t->root, count + 1);
}

int tree_begin(ndxtree_t *t)
{
    int rc;
    forget();
    t->root = 1;
    t->pages = 2;
    t->stride = (t->width + 11) & ~3;
    t->capacity = (PAGE - 8) / t->stride;
    rc = tree_invalidate(t);
    if (rc) return rc;
    memset(block, 0, PAGE);
    return store(t, 1L, block);
}

static byte *slot(ndxtree_t *t, int i)
{
    return block + 4 + i * t->stride;
}

/* NDX writers may pad keys with NULs. Normalise at page read time so
 * order checks, branch comparisons and DBF verification share one key. */
static int normalize_key(byte *key, int width)
{
    int i, padding = 0;
    for (i = 0; i < width; ++i) {
        if (!key[i]) padding = 1;
        if (padding) {
            if (key[i] && key[i] != ' ') return NDX_INVALID;
            key[i] = ' ';
        }
    }
    return DBF_OK;
}

/* Order by unsigned bytes on both signed- and unsigned-char targets. */
static int keycmp(ndxtree_t *t, const char *a, const char *b)
{
    int x, y, width = t->width;
    if (t->numeric) {
        /* Magnitude bits sort from the most significant byte down.
         * Among negative keys the larger magnitude comes first. */
        int negative = a[7] & 128;
        if (negative != (b[7] & 128)) return negative ? -1 : 1;
        while (width) {
            --width;
            x = (byte)a[width];
            y = (byte)b[width];
            if (x != y) return negative ? y - x : x - y;
        }
        return 0;
    }
    while (width--) {
        x = (byte)*a++;
        y = (byte)*b++;
        if (x != y) return x - y;
    }
    return 0;
}

/* Read and validate a page in block. */
static int fetch(ndxtree_t *t, long page, int *n)
{
    long count;
    int i, rc = pageio(t->fd, page, block, 0);
    if (rc) return rc;
    count = number(block);
    if (count < 0 || count > t->capacity) return NDX_INVALID;
    *n = (int)count;
    if (t->numeric) return DBF_OK;
    for (i = 0; i < *n; ++i) {
        rc = normalize_key(slot(t, i) + 8, t->width);
        if (rc) return rc;
    }
    return DBF_OK;
}

/* Leave a private copy of the page in block for the caller to edit. */
static int load(ndxtree_t *t, long page, int *n)
{
    frame_t *f;
    int rc;
    if (page < 1 || page >= t->pages) return NDX_INVALID;
    f = cached(page);
    if (f) {
        memcpy(block, f->data, PAGE);
        *n = (int)number(block);
        return DBF_OK;
    }
    rc = fetch(t, page, n);
    if (!rc) rc = assign(t->fd, page, &f);
    if (!rc) memcpy(f->data, block, PAGE);
    return rc;
}

/* Return with the leaf in block and its insertion/lookup slot in path.
 * A bounded path also makes cycles in a damaged file terminate. */
static int descend(ndxtree_t *t, const char *key, int upper,
                   step_t *path, int *level, int *count)
{
    long pg = t->root;
    int i, d, rc, cmp;
    for (d = 0; d < DEPTH; ++d) {
        rc = load(t, pg, count);
        if (rc) return rc;
        for (i = 0; i < *count; ++i) {
            if (!key) { i = upper ? *count : 0; break; }
            cmp = keycmp(t, key, (char *)slot(t, i) + 8);
            if (cmp < 0 || (!upper && !cmp)) break;
        }
        path[d].page = pg;
        path[d].slot = i;
        if (!number(slot(t, 0))) {
            *level = d;
            return DBF_OK;
        }
        pg = number(slot(t, i));
    }
    return NDX_INVALID;
}

/* NDX leaves have no sibling links. Climb to the first ancestor with
 * another child, then follow that child's near edge to the next leaf.
 * The path is bounded independently of the number of records. */
static int adjacent(ndxtree_t *t, step_t *path, int depth, int reverse,
                    int *count)
{
    int level = depth, n, i, rc, step = reverse ? -1 : 1;
    long page;

    do {
        if (!level) return NDX_MISS;
        --level;
        rc = load(t, path[level].page, &n);
        if (rc) return rc;
        i = path[level].slot + step;
    } while (i < 0 || i > n);

    while (level < depth) {
        path[level].slot = i;
        page = number(slot(t, i));
        rc = load(t, page, &n);
        if (rc || !n) return rc ? rc : NDX_INVALID;
        path[++level].page = page;
        i = reverse ? n : 0;
    }
    *count = n;
    return DBF_OK;
}

int tree_walk(ndxtree_t *t, const char *bound, int reverse,
              ndx_visit_t visit, void *context)
{
    step_t path[DEPTH];
    int depth, n, i, rc, step = reverse ? -1 : 1;
    long budget = t->pages - 1;
    rc = descend(t, bound, reverse, path, &depth, &n);
    if (rc) return rc;
    i = path[depth].slot - (reverse ? 1 : 0);
    for (;;) {
        if (--budget < 0) return NDX_INVALID;
        for (; i >= 0 && i < n; i += step) {
            byte *p = slot(t, i);
            if (number(p)) return NDX_INVALID;
            rc = visit(context, (char *)p + 8, number(p + 4));
            if (rc) return rc;
        }
        rc = adjacent(t, path, depth, reverse, &n);
        if (rc == NDX_MISS) return DBF_OK;
        if (rc) return rc;
        i = reverse ? n - 1 : 0;

    }
}

static void entry(ndxtree_t *t, int i, long child, long rec, const char *key)
{
    byte *p = slot(t, i);
    memset(p, 0, t->stride);
    putlong(p, child);
    putlong(p + 4, rec);
    memcpy(p + 8, key, t->width);
}

/* Divide an overflowing node in scratch. Return the left half in block,
 * the right half in sibling, and the separator to install in the parent. */
static void split(ndxtree_t *t, int n, int branch, char *fence)
{
    int mid = n / 2, first;
    byte *unused;
    /* A leaf keeps its fence as a data key. A branch promotes its
     * fence, keeping that slot's child as the last child on the left. */
    memcpy(fence, slot(t, branch ? mid : mid - 1) + 8, t->width);
    first = branch ? mid + 1 : mid;
    memset(sibling, 0, PAGE);
    putlong(sibling, (long)(n - first));
    memcpy(sibling + 4, slot(t, first), (n - first) * t->stride + 4);
    putlong(block, (long)mid);
    unused = slot(t, mid) + 4;
    memset(unused, 0, block + PAGE - unused);
}

/* A branch stores just the key, so a duplicate group may straddle
 * several leaves. Find the lower bound of the full (key, record) pair.
 * Moving to the next leaf when a group ends preserves the previous
 * leaf's fence. At end of tree, descend again to recover the last path. */
static int locate_pair(ndxtree_t *t, const char *key, long rec,
                       step_t *path, int *depth, int *count)
{
    int i, cmp, rc = descend(t, key, 0, path, depth, count);
    long budget = t->pages - 1;
    if (rc) return rc;
    i = path[*depth].slot;
    while (budget-- > 0) {
        for (; i < *count; ++i) {
            byte *p = slot(t, i);
            cmp = keycmp(t, (char *)p + 8, key);
            if (cmp > 0 || (!cmp && number(p + 4) >= rec)) {
                path[*depth].slot = i;
                return DBF_OK;
            }
        }
        rc = adjacent(t, path, *depth, 0, count);
        if (rc == NDX_MISS) return descend(t, key, 1, path, depth, count);
        if (rc) return rc;
        i = 0;
    }
    return NDX_INVALID;
}

/* Removing a maximum changes exactly one stored fence. Rightmost
 * children have no fence, so carry the new maximum up to the first
 * ancestor where this subtree has a right neighbour. */
static int remove_pair(ndxtree_t *t, const char *key, long rec)
{
    step_t path[DEPTH];
    char maximum[NDX_WIDTH];
    int d, n, i, rc = locate_pair(t, key, rec, path, &d, &n);
    if (rc) return rc;
    i = path[d].slot;
    if (i >= n || number(slot(t, i) + 4) != rec ||
        keycmp(t, (char *)slot(t, i) + 8, key)) return NDX_INVALID;
    if (n == 1 && d) return NDX_REPACK;
    --n;
    memmove(slot(t, i), slot(t, i + 1), (n - i) * t->stride);
    memset(slot(t, n), 0, t->stride);
    putlong(block, (long)n);
    rc = store(t, path[d].page, block);
    if (rc || i != n || !d) return rc;
    memcpy(maximum, slot(t, n - 1) + 8, t->width);
    while (d) {
        --d;
        rc = load(t, path[d].page, &n);
        if (rc) return rc;
        i = path[d].slot;
        if (i < n) {
            if (!memcmp(slot(t, i) + 8, maximum, t->width)) return DBF_OK;
            memcpy(slot(t, i) + 8, maximum, t->width);
            return store(t, path[d].page, block);
        }
    }
    return DBF_OK;
}

static int insert_pair(ndxtree_t *t, const char *key, long rec, int newest)
{
    step_t path[DEPTH];
    char fence[NDX_WIDTH];
    long left = 0, right = 0, pg;
    int n, i, d, rc;
    /* Appends and bulk builds already arrive in increasing record order. */
    if (newest) rc = descend(t, key, 1, path, &d, &n);
    else rc = locate_pair(t, key, rec, path, &d, &n);
    if (rc) return rc;
    for (;;) {
        i = path[d].slot;
        pg = path[d].page;
        /* Shift the old rightmost child pointer along with the entries. */
        memmove(slot(t, i + 1), slot(t, i), (n - i) * t->stride + 4);
        entry(t, i, left, rec, key);
        putlong(slot(t, i + 1), right);
        putlong(block, (long)++n);
        if (n <= t->capacity) return store(t, pg, block);

        split(t, n, left != 0, fence);
        left = pg;
        right = t->pages++;
        rc = store(t, left, block);
        if (!rc) rc = store(t, right, sibling);
        if (rc) return rc;
        key = fence;
        rec = 0;
        if (!d) {
            memset(block, 0, PAGE);
            putlong(block, 1L);
            entry(t, 0, left, 0L, key);
            putlong(slot(t, 1), right);
            t->root = t->pages++;
            return store(t, t->root, block);
        }
        rc = load(t, path[--d].page, &n);
        if (rc) return rc;
    }
}

int tree_insert(ndxtree_t *t, const char *key, long rec)
{
    return insert_pair(t, key, rec, 1);
}

int tree_replace(ndxtree_t *t, const char *oldkey, const char *key, long rec)
{
    int rc;
    if (!memcmp(oldkey, key, t->width)) return DBF_OK;
    rc = remove_pair(t, oldkey, rec);
    if (rc) return rc;
    return insert_pair(t, key, rec, 0);
}

/* Verify a candidate before attaching it. Re-read parent pages on ascent
 * so even a deep tree uses only one page buffer. The visit budget bounds
 * traversal of corrupt links. Empty leaves are valid only at the root. */
int tree_check(ndxtree_t *t, ndx_visit_t visit, void *context)
{
    step_t path[DEPTH];
    long pg = t->root, budget = t->pages - 1, rec, previous = 0;
    int d = 0, n, i, rc, cmp, leafdepth = -1;
    char last[NDX_WIDTH];
    for (;;) {
        if (--budget < 0 || d >= DEPTH) return NDX_INVALID;
        rc = load(t, pg, &n);
        if (rc) return rc;
        if (number(slot(t, 0))) {
            if (!n) return NDX_INVALID;
            path[d].page = pg;
            path[d++].slot = 0;
            pg = number(slot(t, 0));
            continue;
        }
        if (d && !n) return NDX_INVALID;
        if (leafdepth >= 0 && d != leafdepth) return NDX_INVALID;
        leafdepth = d;
        for (i = 0; i < n; ++i) {
            char *k = (char *)slot(t, i) + 8;
            rec = number(slot(t, i) + 4);
            if (number(slot(t, i)) || rec < 1) return NDX_INVALID;
            if (previous) {
                cmp = keycmp(t, last, k);
                if (cmp > 0 || (!cmp && rec <= previous)) return NDX_INVALID;
            }
            rc = visit(context, k, rec);
            if (rc) return rc;
            memcpy(last, k, t->width);
            previous = rec;
        }
        /* The last data key below a child must equal its parent's fence. */
        while (d) {
            rc = load(t, path[d - 1].page, &n);
            if (rc) return rc;
            i = path[d - 1].slot++;
            if (i < n) {
                if (keycmp(t, last, (char *)slot(t, i) + 8)) return NDX_INVALID;
                pg = number(slot(t, i + 1));
                break;
            }
            --d;
        }
        if (!d) return DBF_OK;
    }
}
