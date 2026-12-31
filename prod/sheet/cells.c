/* Rows occupy adjacent spans in the loader-owned EXTRA group. Only the
 * row boundaries live in DATA. Records are sorted by column, with four
 * header bytes (column, kind, text length, state), an optional native
 * double, and unpadded source text. */
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include "cmdseg.h"
#include "sheet.h"

enum { REC_COLUMN, REC_KIND, REC_LENGTH, REC_STATE, REC_HEADER_SIZE };
#define REC_MAX (REC_HEADER_SIZE + sizeof(double) + TEXTLEN)

static cmdseg_t group;
/* Row r occupies [begin(r), begin(r + 1)). Equal offsets denote an empty row.
 * Rows from top on are empty and their start entries are stale, so storing
 * cells in row order never has to shift the offsets of the rows below. */
static unsigned start[ROWS];
static int top;
static unsigned used;

static unsigned begin(int row)
{
    return row < top ? start[row] : used;
}

/* Every access to EXTRA costs a chain of calls, so records are read through
 * this copy of [window_at, window_at + window_size). Writes keep it current. */
static unsigned char window[256];
static unsigned window_at, window_size;

int cells_open(void)
{
    return cmdseg_open(&group, CMD_EXTRA, CMD_RDWR) == 0 && cmdseg_size(&group) >= CELL_BYTES;
}

void cells_clear(void)
{
    top = used = window_size = 0;
}

unsigned long cells_used(void)
{
    return used;
}

/* Failure here means the loader view or the row index is inconsistent.
 * Capacity is checked before a mutation, so this is never a full sheet. */
static void transfer(unsigned pos, void *data, unsigned size, int write)
{
    long done;
    if (cmdseg_seek(&group, (unsigned long)pos) == 0) {
        if (write)
            done = cmdseg_write(&group, data, size);
        else
            done = cmdseg_read(&group, data, size);
        if (done == (long)size)
            return;
    }
    fputs("SHEET: invalid worksheet storage\n", stderr);
    exit(1);
}

/* Borrow size used bytes at pos, at most one record. The next call to
 * borrow or store ends the loan. */
static const unsigned char *borrow(unsigned pos, unsigned size)
{
    if (pos < window_at || pos + size > window_at + window_size) {
        window_at = pos;
        window_size = used - pos;
        if (window_size > sizeof(window))
            window_size = sizeof(window);
        transfer(pos, window, window_size, 0);
    }
    return window + (pos - window_at);
}

static void store(unsigned pos, void *data, unsigned size)
{
    unsigned end = window_at + window_size;
    transfer(pos, data, size, 1);
    if (pos >= window_at && pos + size <= end)
        memcpy(window + (pos - window_at), data, size);
    else if (pos == end && size <= sizeof(window) - window_size) {
        /* Cells stored in order stay readable without another transfer. */
        memcpy(window + window_size, data, size);
        window_size += size;
    } else if (pos < end && pos + size > window_at)
        window_size = 0;
}

static int size_of(const unsigned char *h)
{
    return REC_HEADER_SIZE + h[REC_LENGTH] + (h[REC_KIND] == LABEL ? 0 : sizeof(double));
}

int cell_bytes(Cell *c)
{
    unsigned char h[REC_HEADER_SIZE];
    h[REC_KIND] = c->kind;
    h[REC_LENGTH] = strlen(c->text);
    return c->kind == BLANK ? 0 : size_of(h);
}

/* Find the first record of row at or after col. Return its position, or
 * the end of the row, and set size to its length if it is at col, else 0. */
static unsigned locate(int row, int col, int *size)
{
    unsigned p = begin(row), end = begin(row + 1);
    const unsigned char *h;
    *size = 0;
    while (p < end) {
        h = borrow(p, REC_HEADER_SIZE);
        if (h[REC_COLUMN] >= col) {
            if (h[REC_COLUMN] == col)
                *size = size_of(h);
            break;
        }
        p += size_of(h);
    }
    return p;
}

/* Unpack the record at p and return its size. */
static int unpack(unsigned p, Cell *c)
{
    int size = size_of(borrow(p, REC_HEADER_SIZE));
    const unsigned char *record = borrow(p, size), *data = record + REC_HEADER_SIZE;
    c->col = record[REC_COLUMN];
    c->kind = record[REC_KIND];
    c->state = record[REC_STATE];
    c->value = 0;
    if (c->kind != LABEL) {
        memcpy(&c->value, data, sizeof(double));
        data += sizeof(double);
    }
    memcpy(c->text, data, record[REC_LENGTH]);
    c->text[record[REC_LENGTH]] = 0;
    return size;
}

void cell_get(int row, int col, Cell *c)
{
    int size;
    unsigned p = locate(row, col, &size);
    if (size)
        unpack(p, c);
    else {
        c->col = col;
        c->kind = BLANK;
        c->state = READY;
        c->value = 0;
        c->text[0] = 0;
    }
}

int cell_next(int row, unsigned *cursor, Cell *c)
{
    unsigned p = begin(row) + *cursor;
    if (p >= begin(row + 1))
        return 0;
    *cursor += unpack(p, c);
    return 1;
}

void cell_result(int row, unsigned cursor, int state, double value)
{
    /* The value follows the state byte, which ends the header. */
    unsigned char result[1 + sizeof(double)];
    result[0] = state;
    memcpy(result + 1, &value, sizeof(double));
    store(begin(row) + cursor + REC_STATE, result, sizeof(result));
}

/* Source and destination overlap in EXTRA. On growth, copy back to front
 * so the next unread chunk survives; on shrink, copy front to back. */
static void move_tail(unsigned from, int delta)
{
    unsigned char buf[256];
    unsigned left = used - from, p, n;
    if (left)
        window_size = 0;
    while (left) {
        n = left > sizeof(buf) ? sizeof(buf) : left;
        p = delta > 0 ? from + left - n : from;
        transfer(p, buf, n, 0);
        transfer(p + delta, buf, n, 1);
        if (delta < 0)
            from += n;
        left -= n;
    }
}

/* Resize the packed bytes ending at from. Later rows start delta further. */
static void resize(int row, unsigned from, int delta)
{
    register unsigned *next;
    move_tail(from, delta);
    while (top <= row)
        start[top++] = used;
    for (next = &start[row + 1]; next < &start[top]; ++next)
        *next += delta;
    used += delta;
}

int cell_put(int row, int col, Cell *c)
{
    unsigned char record[REC_MAX], *data = record + REC_HEADER_SIZE;
    int old, size, delta;
    unsigned p = locate(row, col, &old);
    record[REC_COLUMN] = col;
    record[REC_KIND] = c->kind;
    record[REC_LENGTH] = strlen(c->text);
    record[REC_STATE] = c->state;
    size = c->kind == BLANK ? 0 : size_of(record);
    delta = size - old;
    if (delta > 0 && cells_used() + (unsigned)delta > CELL_BYTES)
        return 0;
    if (delta)
        resize(row, p + old, delta);
    if (size) {
        if (c->kind != LABEL) {
            memcpy(data, &c->value, sizeof(double));
            data += sizeof(double);
        }
        memcpy(data, c->text, record[REC_LENGTH]);
        store(p, record, size);
    }
    return 1;
}

void cells_clear_rect(int row, int col, int rows, int cols)
{
    unsigned from, end;
    int r, size;
    for (r = row; r < row + rows; r++) {
        from = locate(r, col, &size);
        end = locate(r, col + cols, &size);
        if (end > from)
            resize(r, end, (int)(from - end));
    }
}

/* Private rollback image for a failed load. It lives only for that load. */
int cells_backup(int fd)
{
    unsigned char block[256];
    unsigned p = 0, left = used, n;
    if (write(fd, &top, sizeof(top)) != sizeof(top) ||
        write(fd, &used, sizeof(used)) != sizeof(used) ||
        write(fd, start, sizeof(start)) != sizeof(start))
        return 0;
    while (left) {
        n = left > sizeof(block) ? sizeof(block) : left;
        transfer(p, block, n, 0);
        if (write(fd, block, n) != n)
            return 0;
        p += n;
        left -= n;
    }
    return 1;
}

int cells_restore(int fd)
{
    unsigned char block[256];
    unsigned p = 0, left, n;
    window_size = 0;
    if (read(fd, &top, sizeof(top)) != sizeof(top) ||
        read(fd, &used, sizeof(used)) != sizeof(used) ||
        read(fd, start, sizeof(start)) != sizeof(start))
        return 0;
    left = used;
    if (left > CELL_BYTES)
        return 0;
    while (left) {
        n = left > sizeof(block) ? sizeof(block) : left;
        if (read(fd, block, n) != n)
            return 0;
        transfer(p, block, n, 1);
        p += n;
        left -= n;
    }
    return 1;
}

/* Only column bytes change when renumbering packed records. Row offsets
 * and record widths therefore remain valid throughout this traversal. */
static void shift_columns(int at, int delta)
{
    int r;
    unsigned cursor;
    unsigned pos;
    unsigned char col;
    Cell c;
    for (r = 0; r < top; ++r) {
        cursor = 0;
        for (;;) {
            pos = begin(r) + cursor;
            if (!cell_next(r, &cursor, &c))
                break;
            if (c.col >= at) {
                col = c.col + delta;
                store(pos, &col, 1);
            }
        }
    }
}

void cells_close_axis(int at, int columns)
{
    int r;
    if (columns)
        shift_columns(at + 1, -1);
    else if (at < top) {
        --top;
        for (r = at; r < top; ++r)
            start[r] = start[r + 1];
    }
}

void cells_open_axis(int at, int columns)
{
    int r;
    if (columns)
        shift_columns(at, 1);
    else if (at < top) {
        /* Rows carry no stored row number. Duplicating the insertion
         * boundary creates an empty row without moving its successors' data. */
        if (top < ROWS)
            ++top;
        for (r = top - 1; r > at; r--)
            start[r] = start[r - 1];
    }
}
