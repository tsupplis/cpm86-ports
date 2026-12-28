/* Document rows, editing, undo and search.
 * Derived from Kilo. Copyright (c) 2016 Salvatore Sanfilippo.
 * Copyright (c) 2026 tsupplis. See LICENSE.md. */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "screen.h"
#include "profile.h"

static editor_state E;
static row_table text;

const editor_state *editorState(void) { return &E; }

int editorRows(void) { return text.numrows; }

line_view editorLine(int line)
{
    line_view result;
    result.chars = text.row[line].chars;
    result.size = text.row[line].size;
    result.eol = text.row[line].eol;
    return result;
}

void editorPlace(int line, int byte)
{
    E.cy = line;
    E.cx = byte;
}

void editorMark(int active)
{
    E.marked = active;
    if (active) {
        E.ax = E.cx;
        E.ay = E.cy;
    }
}

/* Delete and horizontal movement agree on each stored line break. */
void editorStepByte(int direction)
{
    if (direction < 0) {
        if (E.cx)
            --E.cx;
        else if (E.cy)
            E.cx = text.row[--E.cy].size;
    } else if (E.cx < text.row[E.cy].size)
        ++E.cx;
    else if (E.cy + 1 < text.numrows) {
        ++E.cy;
        E.cx = 0;
    }
}

void editorMessage(const char *message)
{
    unsigned n = strlen(message);
    if (n >= sizeof(E.message))
        n = sizeof(E.message) - 1;
    memmove(E.message, message, n);
    E.message[n] = 0;
}

/* Multiple edits can precede a refresh. Preserve the earliest change
 * without requiring the text engine to know about wrapping or screens. */
static int changed_line = -1, changed_byte;

static void changedFrom(int line, int byte)
{
    if (changed_line < 0 || line < changed_line ||
        (line == changed_line && byte < changed_byte)) {
        changed_line = line;
        changed_byte = byte;
    }
}

int editorTakeChange(int *line, int *byte)
{
    if (changed_line < 0)
        return 0;
    *line = changed_line;
    *byte = changed_byte;
    changed_line = -1;
    return 1;
}

/* Grow in groups of 64 until rounding up would exceed the allocator's
 * single-block limit. Near that limit, ask for only the slots needed. */
static int reserveRows(row_table *doc, int needed)
{
    unsigned cap;
    erow *rows;
    if (needed <= doc->cap)
        return 1;
    cap = ((unsigned)needed + 63U) & ~63U;
    if ((unsigned long)cap * sizeof(erow) > ROW_TABLE_LIMIT)
        cap = needed;
    if ((unsigned long)cap * sizeof(erow) > ROW_TABLE_LIMIT)
        return 0;
    rows = realloc(doc->row, cap * sizeof(erow));
    if (!rows)
        return 0;
    doc->row = rows;
    doc->cap = cap;
    return 1;
}

int editorInsertRow(row_table *doc, int at, const char *s, int len, int eol)
{
    erow fresh;
    fresh.chars = malloc(len + 1U);
    if (!fresh.chars)
        return 0;
    memcpy(fresh.chars, s, len);
    fresh.chars[len] = 0;
    fresh.size = len;
    fresh.eol = (unsigned char)eol;
    if (!reserveRows(doc, doc->numrows + 1)) {
        free(fresh.chars);
        return 0;
    }
    memmove(doc->row + at + 1, doc->row + at, (doc->numrows - at) * sizeof(erow));
    doc->row[at] = fresh;
    doc->numrows++;
    return 1;
}

/* Track spare bytes only for the last line typed into. No per-row cost.
 * A first keystroke asks for exactly what it needs. Continued typing
 * grows in 16-byte steps, with an exact-size retry on a crowded heap.
 * A typed-byte undo keeps the allocation. Any operation that may replace
 * or renumber rows must forget it, even when the new row has the same index. */
static int typingLine = -1;
static unsigned typingBytes;

static int editorInsertChar(int c)
{
    erow *r = &text.row[E.cy];
    unsigned needed, bytes;
    char *p = r->chars;
    if (r->size == MAX_LINE)
        return 0;
    needed = r->size + 2U; /* inserted byte and trailing NUL */
    if (typingLine != E.cy || needed > typingBytes) {
        bytes = needed;
        if (typingLine == E.cy && needed <= MAX_LINE + 1U - 15U)
            bytes = (needed + 15U) & ~15U;
        p = realloc(r->chars, bytes);
        if (!p && bytes != needed) {
            bytes = needed;
            p = realloc(r->chars, bytes);
        }
        if (!p)
            return 0;
        r->chars = p;
        typingLine = E.cy;
        typingBytes = bytes;
    }
    memmove(p + E.cx + 1, p + E.cx, r->size - E.cx + 1);
    p[E.cx++] = (char)c;
    r->size++;
    return 1;
}

/* Copy the shorter half. Repeated splits near the start of a long line
 * must not leave a full line allocation behind for each tiny prefix.
 * Some allocators accept a shrink request without freeing any space. */
static int editorInsertNewline(void)
{
    erow *r = &text.row[E.cy];
    int tail = r->size - E.cx;
    char *smaller;

    typingLine = -1;
    /* Insertion can move the row table. Reacquire the original row only
     * after success, so allocation failure cannot change either half. */
    if (E.cx <= tail) {
        if (!editorInsertRow(&text, E.cy, r->chars, E.cx, 2))
            return 0;
        r = &text.row[E.cy + 1];
        if (E.cx)
            memmove(r->chars, r->chars + E.cx, tail + 1);
        r->size = tail; /* original ending stays with the suffix */
    } else {
        if (!editorInsertRow(&text, E.cy + 1, r->chars + E.cx, tail, r->eol))
            return 0;
        r = &text.row[E.cy];
        r->size = E.cx;
        r->chars[E.cx] = 0;
        r->eol = 2;
    }
    if (E.cx && tail) {
        smaller = realloc(r->chars, r->size + 1U);
        if (smaller)
            r->chars = smaller;
    }
    ++E.cy;
    E.cx = 0;
    return 1;
}

/* Shift the suffix and its NUL left. The row keeps its allocation and EOL. */
static void deleteByte(erow *r, int at)
{
    memmove(r->chars + at, r->chars + at + 1, r->size - at);
    r->size--;
}

/* Delete forward. Allocate the joined line before removing its successor. */
static int editorDelete(void)
{
    erow *r = &text.row[E.cy], *next;
    char *p;
    typingLine = -1;
    if (E.cx < r->size) {
        deleteByte(r, E.cx);
    } else {
        next = r + 1;
        if (E.cy + 1 == text.numrows)
            return 1;
        if ((long)r->size + next->size > MAX_LINE ||
            !(p = realloc(r->chars, r->size + next->size + 1U)))
            return 0;
        r->chars = p;
        memcpy(p + r->size, next->chars, next->size + 1);
        r->size += next->size;
        r->eol = next->eol;
        free(next->chars);
        text.numrows--;
        memmove(next, next + 1, (text.numrows - E.cy - 1) * sizeof(erow));
    }
    E.dirty = 1;
    return 1;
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
        r = text.row + y;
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
    int total = text.numrows - (s.endy - s.y + 1) + count;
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
        right = i == count - 1 ? text.row[s.endy].size - s.endx : 0;
        size = (long)left + input[i].size + right;
        out = fresh.rows + i;
        if (size > MAX_LINE || !(out->chars = malloc((unsigned)size + 1))) {
            freeBlock(&fresh);
            return 0;
        }
        cursor = left + input[i].size;
        memcpy(out->chars, text.row[s.y].chars, left);
        memcpy(out->chars + left, input[i].chars, input[i].size);
        memcpy(out->chars + cursor, text.row[s.endy].chars + s.endx, right);
        out->size = (int)size;
        out->chars[out->size] = 0;
        out->eol = i == count - 1 ? text.row[s.endy].eol : input[i].eol;
        ++fresh.count;
    }
    if (!reserveRows(&text, total)) {
        freeBlock(&fresh);
        return 0;
    }
    typingLine = -1;
    for (i = s.y; i <= s.endy; ++i)
        free(text.row[i].chars);
    memmove(text.row + s.y + count, text.row + s.endy + 1, (text.numrows - s.endy - 1) * sizeof(erow));
    memcpy(text.row + s.y, fresh.rows, count * sizeof(erow));
    free(fresh.rows);
    text.numrows = total;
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
    int typed; /* 0 for block operations, -1 for insert, displaced byte for overwrite */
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
    typingLine = -1;
    for (; p; p = p->next) {
        erow *row = text.row + p->index;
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
    } else if (u->typed) {
        /* Undo typing in place, even on a full heap. Input lines cannot
         * contain NUL, so every displaced byte has a positive value. */
        if (u->typed < 0)
            deleteByte(text.row + u->range.y, u->range.x);
        else
            text.row[u->range.y].chars[u->range.x] = (char)u->typed;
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

    if (key == INSERT_KEY) {
        E.overwrite = !E.overwrite;
        editorMessage(E.overwrite ? "Overwrite mode." : "Insert mode.");
        return 1;
    }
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
        editorStepByte(key == BACKSPACE_KEY ? -1 : 1);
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
    else if (E.overwrite && E.cx < text.row[E.cy].size) {
        char *at = text.row[E.cy].chars + E.cx++;
        if (*at == ch) {
            E.marked = 0;
            return 1;
        }
        u.typed = (unsigned char)*at;
        *at = ch;
        ok = 1;
    } else {
        u.typed = -1;
        ok = editorInsertChar(key);
    }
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

/* Search backwards in groups of up to 256 possible match starts. The
 * last byte may cross the group boundary, so shift its scan by length-1.
 * The caller bounds last so line[last + length] is at most the row NUL. */
#define FIND_BLOCK 256
static char *previousExact(char *line, int first, int last, const char *query, int length)
{
    int base, count, tail = length - 1;
    char *hit;
    while (last >= first) {
        count = last - first + 1;
        if (count <= FIND_BLOCK && !line[last + length]) {
            /* A short range ending at the NUL needs just one strstr to
             * reject a miss or establish the leftmost possible answer. */
            hit = strstr(line + first, query);
            if (!hit)
                return NULL;
            base = hit - line;
        } else {
            if (count > FIND_BLOCK)
                count = FIND_BLOCK;
            base = last - count + 1;
            if (!memchr(line + base, *query, count) ||
                (tail && !memchr(line + base + tail, query[tail], count))) {
                last = base - 1;
                continue;
            }
        }
        for (; last >= base; --last)
            if (line[last] == *query && !memcmp(line + last, query, length))
                return line + last;
    }
    return NULL;
}

/* DOS may fold different bytes to the same character. Raw byte filters
 * would incorrectly discard those matches. */
static char *previousFolded(char *line, int first, int last, const char *query,
                            int length, const unsigned char *fold)
{
    int i;
    for (; last >= first; --last) {
        char *candidate = line + last;
        for (i = 0; i < length; ++i)
            if (fold[(unsigned char)candidate[i]] != fold[(unsigned char)query[i]])
                break;
        if (i == length)
            return candidate;
    }
    return NULL;
}

/* Search a complete circuit, including the other side of the starting
 * line after wrapping. Bounds apply to match starts, allowing overlaps. */
int findOccurrence(const char *query, const unsigned char *fold, int row, int column,
                   int direction)
{
    int pass, first, last;
    unsigned length = strlen(query);
    char *line, *hit;
    if (!length || length > MAX_LINE)
        return 0;
    for (pass = 0; pass <= text.numrows; ++pass) {
        line = text.row[row].chars;
        first = 0;
        last = text.row[row].size - (int)length;
        if (pass == 0 || pass == text.numrows) {
            if ((direction > 0) == (pass == 0))
                first = column;
            else if (column < last)
                last = column;
        }
        if (first < 0)
            first = 0;
        if (first <= last) {
            if (direction > 0)
                hit = findLiteral(line + first, query, fold);
            else if (fold)
                hit = previousFolded(line, first, last, query, length, fold);
            else
                hit = previousExact(line, first, last, query, length);
            if (hit && hit - line <= last) {
                E.cy = row;
                E.cx = hit - line;
                return 1;
            }
        }
        row += direction;
        if (row < 0)
            row = text.numrows - 1;
        if (row == text.numrows)
            row = 0;
    }
    return 0;
}

/* Size the result before allocating it. A row needs a skip bitmap only
 * after the first No. Index by source byte, so adjacent and repeated hits
 * stay distinct even when the replacement is empty. */
static int prepareRow(undo_entry *u, int y, char *from, char *to, unsigned char *fold,
                      long *total, match_prompt *review)
{
    erow *row = text.row + y;
    int n = strlen(from), m = strlen(to), changed = 0;
    long size = row->size;
    char *src = row->chars, *scan, *hit, *dst;
    unsigned char *skip = NULL;
    unsigned offset, bytes;
    int action;
    row_change *p;

    while ((hit = findLiteral(src, from, fold)) != NULL) {
        src = hit + n;
        if (m == n && !memcmp(hit, to, n))
            continue;
        if (*review) {
            offset = (unsigned)(hit - row->chars);
            E.cy = y;
            E.cx = offset;
            E.marked = 0;
            action = (*review)(n);
            if (action == MATCH_CANCEL) {
                free(skip);
                return -1;
            }
            if (action == MATCH_REST)
                *review = NULL;
            if (action == MATCH_SKIP) {
                if (!skip) {
                    bytes = ((unsigned)row->size + 7) / 8;
                    skip = malloc(bytes);
                    if (!skip)
                        return 0;
                    memset(skip, 0, bytes);
                }
                skip[offset / 8] |= 1U << (offset % 8);
                continue;
            }
        }
        ++changed;
        size += m - n;
    }
    if (!changed) {
        free(skip);
        return 1;
    }
    if (size > MAX_LINE || !(p = malloc(sizeof(*p)))) {
        free(skip);
        return 0;
    }
    dst = malloc((unsigned)size + 1);
    if (!dst) {
        free(p);
        free(skip);
        return 0;
    }
    p->next = u->changes;
    u->changes = p;
    p->index = y;
    p->size = (int)size;
    p->chars = dst;
    /* scan advances on every hit. src advances only on a replacement,
     * so skipped text travels with the next unchanged prefix. */
    scan = src = row->chars;
    while ((hit = findLiteral(scan, from, fold)) != NULL) {
        unsigned prefix = (unsigned)(hit - src);
        scan = hit + n;
        offset = (unsigned)(hit - row->chars);
        if (skip && (skip[offset / 8] & (1U << (offset % 8))))
            continue;
        memcpy(dst, src, prefix);
        dst += prefix;
        memcpy(dst, to, m);
        dst += m;
        src = scan;
    }
    strcpy(dst, src);
    free(skip);
    *total += changed;
    return 1;
}

/* Prepare changes against the original text. Restore the preview caret
 * before either abandoning the transaction or publishing the new rows. */
int replaceMatches(char *from, char *to, unsigned char *fold, match_prompt review)
{
    undo_entry u;
    long total = 0;
    int y, status = 1;
    if (!*from)
        return 1;
    beginEdit(&u);
    for (y = 0; y < text.numrows; ++y) {
        status = prepareRow(&u, y, from, to, fold, &total, &review);
        if (status <= 0)
            break;
    }
    E.cx = u.cx;
    E.cy = u.cy;
    E.marked = u.marked;
    if (status <= 0) {
        freeChanges(u.changes);
        if (status < 0)
            editorMessage("Replace cancelled.");
        return status < 0;
    }
    if (u.changes) {
        changedFrom(0, 0);
        swapChanges(u.changes);
        rememberEdit(&u);
        E.marked = 0;
        E.dirty = 1;
        if (E.cx > text.row[E.cy].size)
            E.cx = text.row[E.cy].size;
    }
    sprintf(E.message, "%ld replacements.", total);
    return 1;
}

int replaceAll(char *from, char *to, unsigned char *fold)
{
    return replaceMatches(from, to, fold, NULL);
}

void freeRows(row_table *doc)
{
    while (doc->numrows)
        free(doc->row[--doc->numrows].chars);
    free(doc->row);
}

/* Only a complete load reaches here. The clipboard outlives the old rows. */
void installDocument(row_table *doc, const char *name)
{
    typingLine = -1;
    freeRows(&text);
    while (history_count) {
        undo_entry *u = &history[--history_count];
        freeChanges(u->changes);
        releaseBlock(u->removed);
    }
    text = *doc;
    E.cx = E.cy = E.marked = E.ax = E.ay = E.dirty = 0;
    E.message[0] = 0;
    memmove(E.filename, name, strlen(name) + 1);
    changedFrom(0, 0);
}

/* After saving an edit, every older undo position differs from the new
 * disk baseline. A failed save must leave those positions untouched. */
void markSaved(const char *name)
{
    int i;
    memmove(E.filename, name, strlen(name) + 1);
    if (E.dirty) {
        for (i = 0; i < history_count; ++i)
            history[i].dirty = 1;
        E.dirty = 0;
    }
}
