/* Document rows, editing, undo and wrapped display.
 * Derived from Kilo. Copyright (c) 2016 Salvatore Sanfilippo.
 * Copyright (c) 2026 tsupplis. See LICENSE.md. */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "screen.h"
#include "profile.h"

editor_state E;

/* Grow in groups of 64 until rounding up would exceed the allocator's
 * single-block limit. Near that limit, ask for only the slots needed. */
static int reserveRows(int needed)
{
    unsigned cap;
    erow *rows;
    if (needed <= E.cap)
        return 1;
    cap = ((unsigned)needed + 63U) & ~63U;
    if ((unsigned long)cap * sizeof(erow) > ROW_TABLE_LIMIT)
        cap = needed;
    if ((unsigned long)cap * sizeof(erow) > ROW_TABLE_LIMIT)
        return 0;
    rows = realloc(E.row, cap * sizeof(erow));
    if (!rows)
        return 0;
    E.row = rows;
    E.cap = cap;
    return 1;
}

int editorInsertRow(int at, const char *s, int len, int eol)
{
    erow fresh;
    fresh.chars = malloc(len + 1U);
    if (!fresh.chars)
        return 0;
    memcpy(fresh.chars, s, len);
    fresh.chars[len] = 0;
    fresh.size = len;
    fresh.eol = (unsigned char)eol;
    if (!reserveRows(E.numrows + 1)) {
        free(fresh.chars);
        return 0;
    }
    memmove(E.row + at + 1, E.row + at, (E.numrows - at) * sizeof(erow));
    E.row[at] = fresh;
    E.numrows++;
    return 1;
}

static int editorInsertChar(int c)
{
    erow *r = &E.row[E.cy];
    char *p;
    if (r->size == MAX_LINE || !(p = realloc(r->chars, r->size + 2U)))
        return 0;
    r->chars = p;
    memmove(p + E.cx + 1, p + E.cx, r->size - E.cx + 1);
    p[E.cx++] = (char)c;
    r->size++;
    return 1;
}

static int editorInsertNewline(void)
{
    erow *r = &E.row[E.cy];
    char *smaller;
    if (!E.cx) {
        if (!editorInsertRow(E.cy, "", 0, 2))
            return 0;
        ++E.cy;
        return 1;
    }
    if (!editorInsertRow(E.cy + 1, r->chars + E.cx, r->size - E.cx, r->eol))
        return 0;
    /* Inserting the suffix may have moved the row table. Reacquire the
     * prefix before shortening it. Shrinking its allocation is optional. */
    r = &E.row[E.cy++];
    if (E.cx < r->size) {
        smaller = realloc(r->chars, E.cx + 1U);
        if (smaller)
            r->chars = smaller;
    }
    r->size = E.cx;
    r->chars[E.cx] = 0;
    r->eol = 2;
    E.cx = 0;
    return 1;
}

/* Delete forward. Allocate the joined line before removing its successor. */
static int editorDelete(void)
{
    erow *r = &E.row[E.cy], *next;
    char *p;
    if (E.cx < r->size) {
        memmove(r->chars + E.cx, r->chars + E.cx + 1, r->size - E.cx);
        r->size--;
    } else {
        next = r + 1;
        if (E.cy + 1 == E.numrows)
            return 1;
        if ((long)r->size + next->size > MAX_LINE ||
            !(p = realloc(r->chars, r->size + next->size + 1U)))
            return 0;
        r->chars = p;
        memcpy(p + r->size, next->chars, next->size + 1);
        r->size += next->size;
        r->eol = next->eol;
        free(next->chars);
        E.numrows--;
        memmove(next, next + 1, (E.numrows - E.cy - 1) * sizeof(erow));
    }
    E.dirty = 1;
    return 1;
}

static long nextColumn(long col, int c)
{
    return c == '\t' ? (col | 7L) + 1 : col + 1;
}

/* Keep column checkpoints for the caret line and for a different line at
 * the viewport edge. Both tables together occupy 512 bytes with 32-bit longs. */
#define COL_STEP 512
typedef struct {
    int line, blocks;
    long columns[MAX_LINE / COL_STEP + 1];
} column_index;
static column_index layout[2];

void changedFrom(int line, int byte)
{
    int i;
    for (i = 0; i < 2; ++i) {
        column_index *idx = &layout[i];
        if (line < idx->line)
            idx->blocks = 0;
        else if (line == idx->line && byte / COL_STEP < idx->blocks)
            idx->blocks = byte / COL_STEP;
    }
}

static long advanceColumns(char *text, int count, long col)
{
    char *tab;
    while (count && (tab = memchr(text, '\t', count)) != NULL) {
        int run = (int)(tab - text);
        col = nextColumn(col + run, '\t');
        text = tab + 1;
        count -= run + 1;
    }
    return col + count;
}

/* Slot 1 follows the caret line and slot 0 serves other visible lines.
 * Entry n is the display column before byte n * COL_STEP. Rebuild only
 * the suffix that changedFrom invalidated. */
static const long *indexPrefix(int line, int blocks)
{
    column_index *idx = &layout[line == E.cy];
    if (blocks && idx->line != line) {
        idx->line = line;
        idx->blocks = 0;
    }
    while (idx->blocks < blocks) {
        int n = idx->blocks;
        idx->columns[n + 1] = advanceColumns(E.row[line].chars + n * COL_STEP,
                                             COL_STEP, idx->columns[n]);
        ++idx->blocks;
    }
    return idx->columns;
}

static long displayColumn(int line, int bytes)
{
    int block = bytes / COL_STEP;
    int offset = block * COL_STEP;
    const long *cols = indexPrefix(line, block);
    return advanceColumns(E.row[line].chars + offset, bytes - offset, cols[block]);
}

/* Map a display cell back to an insertion point. Every cell inside a tab
 * maps to the tab's byte offset. Columns beyond the line map to its end. */
static int byteAtColumn(int line, long target)
{
    const erow *r = &E.row[line];
    int limit = target < r->size ? (int)target : r->size;
    int lo = 0, hi = limit / COL_STEP, i;
    const long *cols = indexPrefix(line, hi);
    long col, next;
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2;
        if (cols[mid] <= target)
            lo = mid;
        else
            hi = mid - 1;
    }
    i = lo * COL_STEP;
    col = cols[lo];
    if (!memchr(r->chars + i, '\t', limit - i)) {
        long byte = i + (target - col);
        return byte < limit ? (int)byte : limit;
    }
    for (; i < limit; ++i) {
        next = nextColumn(col, r->chars[i]);
        if (next > target)
            break;
        col = next;
    }
    return i;
}

/* A full last row has a continuation only while it holds the insertion
 * cursor just beyond the right margin. Empty lines always occupy one row. */
static int endCursor(int line)
{
    return line == E.cy && E.cx == E.row[line].size;
}

static int lastPart(int line)
{
    erow *r = &E.row[line];
    long cols = displayColumn(line, r->size);
    return (int)((cols && !endCursor(line) ? cols - 1 : cols) / E.width);
}

static screen_row shiftRows(screen_row pos, int count)
{
    while (count < -pos.part && pos.line > 0) {
        count += pos.part + 1;
        pos.part = lastPart(--pos.line);
    }
    while (count > 0) {
        int remaining = lastPart(pos.line) - pos.part;
        if (count <= remaining)
            break;
        if (pos.line == E.numrows - 1) {
            count = remaining;
            break;
        }
        count -= remaining + 1;
        ++pos.line;
        pos.part = 0;
    }
    pos.part += count;
    if (pos.part < 0)
        pos.part = 0;
    return pos;
}

/* Remember the preferred column across short rows. goal is one-based
 * so zero can mean that the next vertical move starts a new sequence. */
static void moveVertical(int rows)
{
    long col = displayColumn(E.cy, E.cx);
    screen_row pos, dest;
    pos.line = E.cy;
    pos.part = (int)(col / E.width);
    if (!E.goal)
        E.goal = (int)(col % E.width) + 1;
    dest = shiftRows(pos, rows);
    if (dest.line != pos.line || dest.part != pos.part) {
        E.cy = dest.line;
        E.cx = byteAtColumn(E.cy, (long)dest.part * E.width + E.goal - 1);
    }
}

void editorMoveCursor(int key)
{
    switch (key) {
    case HOME_KEY:
        E.cx = 0;
        break;
    case END_KEY:
        E.cx = E.row[E.cy].size;
        break;
    case ARROW_LEFT:
        if (E.cx)
            E.cx--;
        else if (E.cy)
            E.cx = E.row[--E.cy].size;
        break;
    case ARROW_RIGHT:
        if (E.cx < E.row[E.cy].size)
            E.cx++;
        else if (E.cy + 1 < E.numrows) {
            E.cy++;
            E.cx = 0;
        }
        break;
    case ARROW_UP:
        moveVertical(-1);
        break;
    case ARROW_DOWN:
        moveVertical(1);
        break;
    case PAGE_UP:
        moveVertical(-E.height);
        break;
    case PAGE_DOWN:
        moveVertical(E.height);
        break;
    }
    if (E.cx > E.row[E.cy].size)
        E.cx = E.row[E.cy].size;
}

typedef struct {
    erow *rows;
    int count;
} block;

/* Clipboard and cut undo records share an immutable selection. Either
 * owner may outlive the other, including across a document change. */
typedef struct {
    block text;
    unsigned owners;
} saved_block;
static saved_block *clipboard;

selection selected(void)
{
    selection s;
    s.y = s.endy = E.cy;
    s.x = s.endx = E.cx;
    if (E.marked) {
        if (E.ay < E.cy || (E.ay == E.cy && E.ax < E.cx)) {
            s.y = E.ay;
            s.x = E.ax;
        } else {
            s.endy = E.ay;
            s.endx = E.ax;
        }
    }
    return s;
}

static void freeBlock(block *b)
{
    while (b->count)
        free(b->rows[--b->count].chars);
    free(b->rows);
    b->rows = NULL;
}

/* Each selected row owns one allocation, including its terminating NUL. */
static int copyBlock(selection s, block *b)
{
    int y, x, end;
    erow *r, *out;
    b->rows = malloc((s.endy - s.y + 1) * sizeof(erow));
    if (!b->rows)
        return 0;
    for (y = s.y; y <= s.endy; ++y) {
        r = E.row + y;
        x = y == s.y ? s.x : 0;
        end = y == s.endy ? s.endx : r->size;
        out = b->rows + b->count;
        out->size = end - x;
        out->chars = malloc(out->size + 1U);
        if (!out->chars) {
            freeBlock(b);
            return 0;
        }
        memcpy(out->chars, r->chars + x, out->size);
        out->chars[out->size] = 0;
        out->eol = (unsigned char)(y == s.endy ? 0 : r->eol);
        ++b->count;
    }
    return 1;
}

static saved_block *saveBlock(selection s)
{
    saved_block *saved = malloc(sizeof(*saved));
    if (saved) {
        saved->owners = 1;
        saved->text.count = 0;
        if (!copyBlock(s, &saved->text)) {
            free(saved);
            return NULL;
        }
    }
    return saved;
}

static void releaseBlock(saved_block *saved)
{
    if (saved && --saved->owners == 0) {
        freeBlock(&saved->text);
        free(saved);
    }
}

/* Splice whole rows only after every allocation succeeds. Preserve each
 * copied separator and the original line ending following the replacement. */
static int replaceBlock(selection s, const erow *input, int count)
{
    block fresh;
    int total = E.numrows - (s.endy - s.y + 1) + count;
    int i, left, right, cursor = 0;
    erow *out;
    long size;
    if ((unsigned long)total * sizeof(erow) > ROW_TABLE_LIMIT)
        return 0;
    fresh.count = 0;
    fresh.rows = malloc(count * sizeof(erow));
    if (!fresh.rows)
        return 0;
    for (i = 0; i < count; ++i) {
        left = i == 0 ? s.x : 0;
        right = i == count - 1 ? E.row[s.endy].size - s.endx : 0;
        size = (long)left + input[i].size + right;
        out = fresh.rows + i;
        if (size > MAX_LINE || !(out->chars = malloc((unsigned)size + 1))) {
            freeBlock(&fresh);
            return 0;
        }
        cursor = left + input[i].size;
        memcpy(out->chars, E.row[s.y].chars, left);
        memcpy(out->chars + left, input[i].chars, input[i].size);
        memcpy(out->chars + cursor, E.row[s.endy].chars + s.endx, right);
        out->size = (int)size;
        out->chars[out->size] = 0;
        out->eol = i == count - 1 ? E.row[s.endy].eol : input[i].eol;
        ++fresh.count;
    }
    if (!reserveRows(total)) {
        freeBlock(&fresh);
        return 0;
    }
    for (i = s.y; i <= s.endy; ++i)
        free(E.row[i].chars);
    memmove(E.row + s.y + count, E.row + s.endy + 1, (E.numrows - s.endy - 1) * sizeof(erow));
    memcpy(E.row + s.y, fresh.rows, count * sizeof(erow));
    free(fresh.rows);
    E.numrows = total;
    E.cy = s.y + count - 1;
    E.cx = cursor;
    E.marked = 0;
    E.dirty = 1;
    return 1;
}

int copySelection(selection s)
{
    saved_block *saved;
    if (s.y == s.endy && s.x == s.endx) {
        strcpy(E.message, SELECT_HINT);
        return 1;
    }
    saved = saveBlock(s);
    if (!saved)
        return 0;
    releaseBlock(clipboard);
    clipboard = saved;
    strcpy(E.message, "Copied.");
    return 1;
}

/* A local edit owns the removed bytes and records the range to replace on
 * undo. Global replace owns the old buffers for changed rows instead. Row
 * indices remain valid because later edits must be undone first. */
#define UNDO_DEPTH 5
typedef struct row_change {
    int index, size;
    char *chars;
    struct row_change *next;
} row_change;
typedef struct {
    row_change *changes;
    saved_block *removed;
    selection range;
    int cx, cy, ax, ay, marked, dirty;
} undo_entry;
static undo_entry history[UNDO_DEPTH];
static int history_count;
static erow empty_row = {"", 0, 0};

static void freeChanges(row_change *p)
{
    while (p) {
        row_change *next = p->next;
        free(p->chars);
        free(p);
        p = next;
    }
}

/* The same swap commits prepared text and later restores the original. */
static void swapChanges(row_change *p)
{
    for (; p; p = p->next) {
        erow *row = E.row + p->index;
        char *chars = row->chars;
        int size = row->size;
        row->chars = p->chars;
        row->size = p->size;
        p->chars = chars;
        p->size = size;
    }
}

static void beginEdit(undo_entry *u)
{
    memset(u, 0, sizeof(*u));
    u->cx = E.cx;
    u->cy = E.cy;
    u->marked = E.marked;
    u->ax = E.ax;
    u->ay = E.ay;
    u->dirty = E.dirty;
}

/* Transfer the completed entry's buffers to history. Evict the oldest
 * entry only after the new edit has succeeded. */
static void rememberEdit(const undo_entry *u)
{
    if (history_count == UNDO_DEPTH) {
        freeChanges(history[0].changes);
        releaseBlock(history[0].removed);
        --history_count;
        memmove(history, history + 1, history_count * sizeof(*u));
    }
    history[history_count++] = *u;
}

int undoEdit(void)
{
    undo_entry *u;
    erow *rows;
    int count;
    if (!history_count) {
        strcpy(E.message, "Nothing to undo.");
        return 1;
    }
    u = history + history_count - 1;
    rows = u->removed ? u->removed->text.rows : &empty_row;
    count = u->removed ? u->removed->text.count : 1;
    if (u->changes) {
        changedFrom(0, 0);
        swapChanges(u->changes);
        freeChanges(u->changes);
    } else if (!replaceBlock(u->range, rows, count))
        return 0;
    changedFrom(u->range.y, u->range.x);
    E.cx = u->cx;
    E.cy = u->cy;
    E.ax = u->ax;
    E.ay = u->ay;
    E.marked = u->marked;
    E.dirty = u->dirty;
    releaseBlock(u->removed);
    --history_count;
    strcpy(E.message, "Undone.");
    return 1;
}

int applyEdit(int key, selection s)
{
    undo_entry u;
    erow insert[2];
    char ch = (char)key;
    int has_selection = s.y != s.endy || s.x != s.endx;
    int ok;

    if (key == CTRL_KEY('X') && !has_selection)
        return copySelection(s);
    if (key == CTRL_KEY('V') && !clipboard) {
        strcpy(E.message, "Clipboard is empty.");
        return 1;
    }
    beginEdit(&u);
    /* Turn a one-byte deletion into a range. Moving across a row boundary
     * selects its newline, so joining lines uses the same undo path. */
    if (!has_selection && (key == BACKSPACE_KEY || key == DEL_KEY)) {
        editorMoveCursor(key == BACKSPACE_KEY ? ARROW_LEFT : ARROW_RIGHT);
        if (key == BACKSPACE_KEY) {
            s.x = E.cx;
            s.y = E.cy;
        } else {
            s.endx = E.cx;
            s.endy = E.cy;
        }
        E.cx = u.cx;
        E.cy = u.cy;
        if (s.y == s.endy && s.x == s.endx)
            return 1;
    }
    if (s.y != s.endy || s.x != s.endx) {
        u.removed = saveBlock(s);
        if (!u.removed)
            return 0;
    }
    if (key == CTRL_KEY('X')) {
        ok = replaceBlock(s, &empty_row, 1);
        if (ok) {
            releaseBlock(clipboard);
            clipboard = u.removed;
            ++clipboard->owners;
            strcpy(E.message, "Cut.");
        }
    } else if (key == CTRL_KEY('V'))
        ok = replaceBlock(s, clipboard->text.rows, clipboard->text.count);
    else if (has_selection) {
        insert[0] = empty_row;
        insert[0].chars = &ch;
        insert[0].size = key == TAB_KEY || (key >= 32 && key <= 255);
        insert[0].eol = 2;
        insert[1] = empty_row;
        ok = replaceBlock(s, insert, key == ENTER_KEY ? 2 : 1);
    } else if (key == BACKSPACE_KEY || key == DEL_KEY) {
        E.cx = s.x;
        E.cy = s.y;
        ok = editorDelete();
    } else if (key == ENTER_KEY)
        ok = editorInsertNewline();
    else
        ok = editorInsertChar(key);
    if (!ok) {
        E.cx = u.cx;
        E.cy = u.cy;
        releaseBlock(u.removed);
        return 0;
    }
    E.marked = 0;
    E.dirty = 1;
    changedFrom(s.y, s.x);
    /* Undo replaces what this edit inserted. Its end is the new caret,
     * even if the old selection spanned several rows and is now empty. */
    u.range = s;
    u.range.endx = E.cx;
    u.range.endy = E.cy;
    rememberEdit(&u);
    return 1;
}

static int before(screen_row a, screen_row b)
{
    return a.line < b.line || (a.line == b.line && a.part < b.part);
}

/* Keep the caret visible in wrapped coordinates, then paint from top.
 * The selection stays in file bytes until each displayed row is built.
 * Highlighting the blank tail of a row makes a selected newline visible. */
void editorRefreshScreen(void)
{
    char line[81], status[100];
    long cursor = displayColumn(E.cy, E.cx);
    screen_row caret, earliest, pos;
    selection s;
    int i, y, n, first, last, start, end, cursor_row = 0;
    erow *r;

    s = selected();
    caret.line = E.cy;
    caret.part = (int)(cursor / E.width);
    earliest = shiftRows(caret, 1 - E.height);
    if (before(caret, E.top))
        E.top = caret;
    else if (before(E.top, earliest))
        E.top = earliest;
    else if (E.top.part && E.top.part > lastPart(E.top.line))
        E.top.part = lastPart(E.top.line);

    pos = E.top;
    i = byteAtColumn(pos.line, (long)pos.part * E.width);
    for (y = 0; y < E.height; ++y) {
        n = first = last = 0;
        if (pos.line == E.numrows)
            line[n++] = '~';
        else {
            if (pos.line == caret.line && pos.part == caret.part)
                cursor_row = y;
            r = &E.row[pos.line];
            start = pos.line == s.y ? s.x : 0;
            end = pos.line == s.endy ? s.endx : r->size;
            if (pos.line < s.y || pos.line > s.endy)
                end = 0;
            if (pos.line == E.cy && E.matchlen) {
                start = E.cx;
                end = start + E.matchlen;
            }
            /* Both supported widths are multiples of the eight-column tab
             * stop. A tab therefore ends at or before the next wrap. */
            for (; i < r->size && n < E.width; ++i) {
                unsigned char c = r->chars[i];
                if (i == start)
                    first = n;
                if (c == '\t') {
                    int spaces = 8 - (n & 7);
                    memset(line + n, ' ', spaces);
                    n += spaces;
                } else
                    line[n++] = (char)(c < 32 ? '?' : c);
                if (i >= start && i < end)
                    last = n;
            }
            if (n == E.width && (i < r->size || endCursor(pos.line)))
                ++pos.part;
            else {
                if (pos.line >= s.y && pos.line < s.endy) {
                    if (start == r->size)
                        first = n;
                    last = E.width;
                }
                ++pos.line;
                pos.part = i = 0;
            }
        }
        screenLine(y, line, n, 7, first, last);
    }
    sprintf(status, EDITOR_NAME " %.32s%s  Ln %d/%d Col %ld", *E.filename ? E.filename : "[Untitled]",
            E.dirty ? " *" : "", E.cy + 1, E.numrows, cursor + 1);
    screenLine(E.height, status, strlen(status), 0x70, 0, 0);
    screenLine(E.height + 1, E.message, strlen(E.message), 7, 0, 0);
    screenCursor(cursor_row, (int)(cursor % E.width));
}

static char *findLiteral(char *text, const char *query, const unsigned char *fold)
{
    unsigned i;
    if (!fold)
        return strstr(text, query);
    for (; *text; ++text) {
        for (i = 0; query[i]; ++i)
            if (!text[i] || fold[(unsigned char)text[i]] != fold[(unsigned char)query[i]])
                break;
        if (!query[i])
            return text;
    }
    return NULL;
}

/* Search a complete circuit, including the other side of the starting
 * line after wrapping. Bounds apply to match starts, allowing overlaps. */
int findOccurrence(const char *query, const unsigned char *fold, int row, int column,
                   int direction)
{
    int pass, first, last;
    char *line, *scan, *hit, *best;
    for (pass = 0; pass <= E.numrows; ++pass) {
        line = E.row[row].chars;
        first = 0;
        last = E.row[row].size;
        if (pass == 0 || pass == E.numrows) {
            if ((direction > 0) == (pass == 0))
                first = column;
            else
                last = column;
        }
        best = NULL;
        if (first < 0)
            first = 0;
        if (first <= last) {
            scan = line + first;
            while ((hit = findLiteral(scan, query, fold)) != NULL && hit - line <= last) {
                best = hit;
                if (direction > 0)
                    break;
                scan = hit + 1;
            }
        }
        if (best) {
            E.cy = row;
            E.cx = best - line;
            return 1;
        }
        row += direction;
        if (row < 0)
            row = E.numrows - 1;
        if (row == E.numrows)
            row = 0;
    }
    return 0;
}

/* Match non-overlapping occurrences in the original row. The sizing pass
 * skips byte-identical replacements and checks the 16-bit line limit. */
static int prepareRow(undo_entry *u, int y, char *from, char *to, unsigned char *fold,
                      long *total)
{
    erow *row = E.row + y;
    int n = strlen(from), m = strlen(to), changed = 0;
    long size = row->size;
    char *src = row->chars, *hit, *dst;
    row_change *p;
    while ((hit = findLiteral(src, from, fold)) != NULL) {
        if (m != n || memcmp(hit, to, n))
            ++changed;
        size += m - n;
        src = hit + n;
    }
    if (!changed)
        return 1;
    if (size > MAX_LINE)
        return 0;
    p = malloc(sizeof(*p));
    if (!p)
        return 0;
    dst = malloc((unsigned)size + 1U);
    if (!dst) {
        free(p);
        return 0;
    }
    p->next = u->changes;
    u->changes = p;
    p->index = y;
    p->size = (int)size;
    p->chars = dst;
    src = row->chars;
    while ((hit = findLiteral(src, from, fold)) != NULL) {
        unsigned prefix = (unsigned)(hit - src);
        memcpy(dst, src, prefix);
        dst += prefix;
        memcpy(dst, to, m);
        dst += m;
        src = hit + n;
    }
    strcpy(dst, src);
    *total += changed;
    return 1;
}

/* Build all changed rows before touching the document. After the swap the
 * pending entry owns the originals, so undo needs no further allocation. */
int replaceAll(char *from, char *to, unsigned char *fold)
{
    undo_entry u;
    long total = 0;
    int y;
    if (!*from)
        return 1;
    beginEdit(&u);
    for (y = 0; y < E.numrows; ++y) {
        if (!prepareRow(&u, y, from, to, fold, &total)) {
            freeChanges(u.changes);
            return 0;
        }
    }
    if (u.changes) {
        changedFrom(0, 0);
        swapChanges(u.changes);
        rememberEdit(&u);
        E.marked = 0;
        E.dirty = 1;
        if (E.cx > E.row[E.cy].size)
            E.cx = E.row[E.cy].size;
    }
    sprintf(E.message, "%ld replacements.", total);
    return 1;
}

void freeRows(editor_state *doc)
{
    while (doc->numrows)
        free(doc->row[--doc->numrows].chars);
    free(doc->row);
}


/* Opening a document discards its undo records; the clipboard has its own owner. */
void forgetHistory(void)
{
    while (history_count) {
        undo_entry *u = &history[--history_count];
        freeChanges(u->changes);
        releaseBlock(u->removed);
    }
}

void markHistoryDirty(void)
{
    int i;
    for (i = 0; i < history_count; ++i)
        history[i].dirty = 1;
}
