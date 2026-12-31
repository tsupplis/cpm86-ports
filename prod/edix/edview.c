/* Wrapped layout, cursor movement and rendering.
 * Derived from Kilo. Copyright (c) 2016 Salvatore Sanfilippo.
 * Copyright (c) 2026 tsupplis. See LICENSE.md. */

#include <stdio.h>
#include <string.h>
#include "edcore.h"
#include "edview.h"
#include "screen.h"
#include "profile.h"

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

static void updateLayout(void)
{
    int line, byte, i;
    if (!editorTakeChange(&line, &byte))
        return;
    for (i = 0; i < 2; ++i) {
        column_index *idx = &layout[i];
        if (line < idx->line)
            idx->blocks = 0;
        else if (line == idx->line && byte / COL_STEP < idx->blocks)
            idx->blocks = byte / COL_STEP;
    }
}

static long advanceColumns(const char *text, int count, long col)
{
    const char *tab;
    while (count && (tab = memchr(text, '\t', count))) {
        int run = (int)(tab - text);
        col = nextColumn(col + run, '\t');
        text = tab + 1;
        count -= run + 1;
    }
    return col + count;
}

/* Slot 1 follows the caret line and slot 0 serves other visible lines.
 * Entry n is the display column before byte n * COL_STEP. Rebuild only
 * the suffix that the last edit invalidated. */
static const long *indexPrefix(int line, int blocks)
{
    column_index *idx = &layout[line == editorState()->cy];
    const char *chars;
    if (!blocks)
        return idx->columns;
    if (idx->line != line) {
        idx->line = line;
        idx->blocks = 0;
    }
    if (idx->blocks >= blocks)
        return idx->columns;
    chars = editorLine(line).chars;
    while (idx->blocks < blocks) {
        int n = idx->blocks;
        idx->columns[n + 1] = advanceColumns(chars + n * COL_STEP,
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
    return advanceColumns(editorLine(line).chars + offset, bytes - offset, cols[block]);
}

/* Map a display cell back to an insertion point. Every cell inside a tab
 * maps to the tab's byte offset. Columns beyond the line map to its end. */
static int byteAtColumn(int line, long target)
{
    line_view r;
    int limit, lo = 0, hi, i;
    const long *cols;
    long col, next;
    r = editorLine(line);
    limit = target < r.size ? (int)target : r.size;
    hi = limit / COL_STEP;
    cols = indexPrefix(line, hi);
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2;
        if (cols[mid] <= target)
            lo = mid;
        else
            hi = mid - 1;
    }
    i = lo * COL_STEP;
    col = cols[lo];
    if (!memchr(r.chars + i, '\t', limit - i)) {
        long byte = i + (target - col);
        return byte < limit ? (int)byte : limit;
    }
    for (; i < limit; ++i) {
        next = nextColumn(col, r.chars[i]);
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
    return line == editorState()->cy && editorState()->cx == editorLine(line).size;
}

static int lastPart(int line, int width)
{
    long cols = displayColumn(line, editorLine(line).size);
    return (int)((cols && !endCursor(line) ? cols - 1 : cols) / width);
}

static screen_row shiftRows(screen_row pos, int count, int width)
{
    while (count < -pos.part && pos.line > 0) {
        count += pos.part + 1;
        pos.part = lastPart(--pos.line, width);
    }
    while (count > 0) {
        int remaining = lastPart(pos.line, width) - pos.part;
        if (count <= remaining)
            break;
        if (pos.line == editorRows() - 1) {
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
static void moveVertical(editor_view *view, int rows)
{
    const editor_state *doc = editorState();
    long col;
    screen_row pos, dest;
    updateLayout();
    col = displayColumn(doc->cy, doc->cx);
    pos.line = doc->cy;
    pos.part = (int)(col / view->width);
    if (!view->goal)
        view->goal = (int)(col % view->width) + 1;
    dest = shiftRows(pos, rows, view->width);
    if (dest.line != pos.line || dest.part != pos.part) {
        editorPlace(dest.line, byteAtColumn(dest.line, (long)dest.part * view->width + view->goal - 1));
    }
}

/* Identifier characters form words. Treat code-page bytes as letters
 * so navigation never breaks a name at an accented character. */
static int wordByte(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_' || c >= 128;
}

/* Walk logical rows, ignoring display wraps. A line break separates two
 * words even when neither line contains a space. */
static void moveWord(int forward)
{
    int line = editorState()->cy, x = editorState()->cx;
    line_view r;
    r = editorLine(line);
    if (forward) {
        while (x < r.size && wordByte(r.chars[x]))
            ++x;
        for (;;) {
            while (x < r.size && !wordByte(r.chars[x]))
                ++x;
            if (x < r.size || line + 1 == editorRows())
                break;
            r = editorLine(++line);
            x = 0;
        }
    } else {
        for (;;) {
            while (x && !wordByte(r.chars[x - 1]))
                --x;
            if (x || !line)
                break;
            r = editorLine(--line);
            x = r.size;
        }
        while (x && wordByte(r.chars[x - 1]))
            --x;
    }
    editorPlace(line, x);
}

void editorMoveCursor(editor_view *view, int key)
{
    int line = editorState()->cy;
    switch (key) {
    case WORD_LEFT:
    case WORD_RIGHT:
        moveWord(key == WORD_RIGHT);
        break;
    case HOME_KEY:
        editorPlace(line, 0);
        break;
    case END_KEY:
        editorPlace(line, editorLine(line).size);
        break;
    case ARROW_LEFT:
    case ARROW_RIGHT:
        editorStepByte(key == ARROW_LEFT ? -1 : 1);
        break;
    case ARROW_UP:
        moveVertical(view, -1);
        break;
    case ARROW_DOWN:
        moveVertical(view, 1);
        break;
    case PAGE_UP:
        moveVertical(view, -view->height);
        break;
    case PAGE_DOWN:
        moveVertical(view, view->height);
        break;
    }
}

/* Shorten a long path from the left. Both limits leave room for a complete
 * 8.3 name after the ellipsis. */
static const char *shortName(const char *path, int width, const char **ellipsis)
{
    int length = strlen(path), limit = width == 40 ? 15 : 32;
    *ellipsis = length > limit ? "..." : "";
    return length > limit ? path + length - (limit - 3) : path;
}

static int before(screen_row a, screen_row b)
{
    return a.line < b.line || (a.line == b.line && a.part < b.part);
}

/* One screen row under construction, with its highlighted columns. */
typedef struct {
    char text[81];
    int size, first, last;
} display_row;

/* Copy up to count bytes and stop before a control character. */
static int copyPlain(char *to, const char *from, int count)
{
    int left = count;
    while (left && (unsigned char)*from >= 32) {
        *to++ = *from++;
        --left;
    }
    return count - left;
}

/* Show a line from byte i until the row is full. Return the next byte. Bytes
 * from start up to end are highlighted. Both supported widths are multiples
 * of the eight-column tab stop, so a tab ends at or before the next wrap. */
static int fillRow(display_row *out, line_view r, int i, int width, int start, int end)
{
    int n = 0, bytes, cells, stop;
    while (i < r.size && n < width) {
        bytes = r.size - i < width - n ? r.size - i : width - n;
        bytes = cells = copyPlain(out->text + n, r.chars + i, bytes);
        if (!bytes) {
            bytes = cells = 1;
            if (r.chars[i] == '\t') {
                cells = 8 - (n & 7);
                memset(out->text + n, ' ', cells);
            } else
                out->text[n] = '?';
        }
        if (start >= i && start < i + bytes)
            out->first = n + start - i;
        stop = end < i + bytes ? end : i + bytes;
        n += cells;
        i += bytes;
        if (stop > start && stop > i - bytes)
            out->last = n - (i - stop);
    }
    out->size = n;
    return i;
}

/* Count the screen rows from one position to another, negative if to comes
 * first. The count stops once it is too large to matter. */
static int rowsBetween(const editor_view *view, screen_row from, screen_row to)
{
    int n = 0;
    if (before(to, from))
        return -rowsBetween(view, to, from);
    while (n < 2 * view->height && before(from, to)) {
        from = shiftRows(from, 1, view->width);
        ++n;
    }
    return n;
}

/* Most of the text stays visible when the view moves by less than a page, or
 * the document gains or loses lines at the caret. Move that part of the
 * screen first. A wrong guess costs time only: later painting corrects it.
 * The change begins at the old or the new caret, whichever comes first. At
 * the left margin that row moves too. */
static void scrollRows(const editor_view *view, int count, screen_row caret, int col)
{
    int first = 0;
    if (!count && view->rows != editorRows()) {
        count = view->rows - editorRows();
        if (before(caret, view->at))
            first = rowsBetween(view, view->top, caret);
        else {
            first = view->caret;
            col = view->col;
        }
        if (col)
            ++first;
    }
    if (count && first + (count < 0 ? -count : count) < view->height)
        screenScroll(first, view->height - 1, count);
}

/* Keep the caret visible in wrapped coordinates, then paint from top.
 * The selection stays in file bytes until each displayed row is built.
 * Highlighting the blank tail of a row makes a selected newline visible.
 * If only the caret moved, paint just the rows that scrolled into view. If
 * its line changed too but wraps as before, paint just that line. */
void editorRefreshScreen(editor_view *view)
{
    const editor_state *doc = editorState();
    char status[100];
    display_row line;
    const char *name, *ellipsis;
    long cursor;
    screen_row caret, earliest, pos, old;
    selection s;
    int i, y, start, end, count, edge, parts, caret_col, from = 0, to = view->height;
    line_view r;

    updateLayout();
    cursor = displayColumn(doc->cy, doc->cx);
    s = selected();
    caret.line = doc->cy;
    caret.part = (int)(cursor / view->width);
    caret_col = (int)(cursor % view->width);
    earliest = shiftRows(caret, 1 - view->height, view->width);
    old = view->top;
    if (before(caret, view->top))
        view->top = caret;
    else if (before(view->top, earliest))
        view->top = earliest;
    else if (view->top.part && view->top.part > lastPart(view->top.line, view->width))
        view->top.part = lastPart(view->top.line, view->width);

    count = rowsBetween(view, old, view->top);
    scrollRows(view, count, caret, caret_col);
    /* A caret just past a full row adds a screen row, so moving it to or from
     * there also moves the text below. */
    edge = cursor && !caret_col && doc->cx == editorLine(doc->cy).size;
    parts = lastPart(caret.line, view->width);
    if (view->moved && !edge && !view->edge && count > -to && count < to &&
        (view->changed < 0 || (!count && view->changed == caret.line &&
                               view->at.line == caret.line && view->parts == parts))) {
        view->caret += rowsBetween(view, view->at, caret) - count;
        if (view->changed >= 0) {
            from = view->caret - caret.part;
            if (from + parts + 1 < to)
                to = from + parts + 1;
            if (from < 0)
                from = 0;
        } else if (count > 0)
            from = to - count;
        else
            to = -count;
    }
    view->at = caret;
    view->col = caret_col;
    view->edge = edge;
    view->parts = parts;
    view->rows = editorRows();
    pos = shiftRows(view->top, from, view->width);
    i = byteAtColumn(pos.line, (long)pos.part * view->width);
    for (y = from; y < to; ++y) {
        line.size = line.first = line.last = 0;
        if (pos.line == editorRows())
            line.text[line.size++] = '~';
        else {
            if (pos.line == caret.line && pos.part == caret.part)
                view->caret = y;
            r = editorLine(pos.line);
            start = pos.line == s.y ? s.x : 0;
            end = pos.line == s.endy ? s.endx : r.size;
            if (pos.line < s.y || pos.line > s.endy)
                end = 0;
            if (pos.line == doc->cy && view->matchlen) {
                start = doc->cx;
                end = start + view->matchlen;
            }
            i = fillRow(&line, r, i, view->width, start, end);
            if (line.size == view->width && (i < r.size || endCursor(pos.line)))
                ++pos.part;
            else {
                if (pos.line >= s.y && pos.line < s.endy) {
                    if (start == r.size)
                        line.first = line.size;
                    line.last = view->width;
                }
                ++pos.line;
                pos.part = i = 0;
            }
        }
        screenLine(y, line.text, line.size, 7, line.first, line.last);
    }
    name = shortName(*doc->filename ? doc->filename : "[Untitled]", view->width, &ellipsis);
    sprintf(status, EDITOR_NAME " %s%s%s%s  Ln %d/%d Col %ld",
            doc->overwrite ? "OVR " : "", ellipsis, name,
            doc->dirty ? " *" : "", doc->cy + 1, editorRows(), cursor + 1);
    screenLine(view->height, status, strlen(status), 0x70, 0, 0);
    screenLine(view->height + 1, doc->message, strlen(doc->message), 7, 0, 0);
    screenCursor(view->caret, caret_col);
}
