/* Wrapped layout, cursor movement and rendering.
 * Derived from Kilo. Copyright (c) 2016 Salvatore Sanfilippo.
 * Copyright (c) 2026 tsupplis. See LICENSE.md. */

#include <stdio.h>
#include <string.h>
#include "editor.h"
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

static int before(screen_row a, screen_row b)
{
    return a.line < b.line || (a.line == b.line && a.part < b.part);
}

/* Keep the caret visible in wrapped coordinates, then paint from top.
 * The selection stays in file bytes until each displayed row is built.
 * Highlighting the blank tail of a row makes a selected newline visible. */
void editorRefreshScreen(editor_view *view)
{
    const editor_state *doc = editorState();
    char line[81], status[100];
    long cursor;
    screen_row caret, earliest, pos;
    selection s;
    int i, y, n, first, last, start, end, cursor_row = 0;
    line_view r;

    updateLayout();
    cursor = displayColumn(doc->cy, doc->cx);
    s = selected();
    caret.line = doc->cy;
    caret.part = (int)(cursor / view->width);
    earliest = shiftRows(caret, 1 - view->height, view->width);
    if (before(caret, view->top))
        view->top = caret;
    else if (before(view->top, earliest))
        view->top = earliest;
    else if (view->top.part && view->top.part > lastPart(view->top.line, view->width))
        view->top.part = lastPart(view->top.line, view->width);

    pos = view->top;
    i = byteAtColumn(pos.line, (long)pos.part * view->width);
    for (y = 0; y < view->height; ++y) {
        n = first = last = 0;
        if (pos.line == editorRows())
            line[n++] = '~';
        else {
            if (pos.line == caret.line && pos.part == caret.part)
                cursor_row = y;
            r = editorLine(pos.line);
            start = pos.line == s.y ? s.x : 0;
            end = pos.line == s.endy ? s.endx : r.size;
            if (pos.line < s.y || pos.line > s.endy)
                end = 0;
            if (pos.line == doc->cy && view->matchlen) {
                start = doc->cx;
                end = start + view->matchlen;
            }
            /* Both supported widths are multiples of the eight-column tab
             * stop. A tab therefore ends at or before the next wrap. */
            for (; i < r.size && n < view->width; ++i) {
                unsigned char c = r.chars[i];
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
            if (n == view->width && (i < r.size || endCursor(pos.line)))
                ++pos.part;
            else {
                if (pos.line >= s.y && pos.line < s.endy) {
                    if (start == r.size)
                        first = n;
                    last = view->width;
                }
                ++pos.line;
                pos.part = i = 0;
            }
        }
        screenLine(y, line, n, 7, first, last);
    }
    sprintf(status, EDITOR_NAME " %s%.32s%s  Ln %d/%d Col %ld",
            doc->overwrite ? "OVR " : "", *doc->filename ? doc->filename : "[Untitled]",
            doc->dirty ? " *" : "", doc->cy + 1, editorRows(), cursor + 1);
    screenLine(view->height, status, strlen(status), 0x70, 0, 0);
    screenLine(view->height + 1, doc->message, strlen(doc->message), 7, 0, 0);
    screenCursor(cursor_row, (int)(cursor % view->width));
}
