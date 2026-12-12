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
#include "formula.h"

enum { REC_COLUMN, REC_KIND, REC_LENGTH, REC_STATE, REC_HEADER_SIZE };

static cmdseg_t group;
/* Row r occupies [start[r], start[r+1]). Equal offsets denote an empty
 * row. The sentinel start[ROWS] is also the number of used EXTRA bytes. */
static unsigned long start[ROWS + 1];

int cells_open(void)
{
    return cmdseg_open(&group, CMD_EXTRA, CMD_RDWR) == 0 && cmdseg_size(&group) >= CELL_BYTES;
}

void cells_clear(void)
{
    memset(start, 0, sizeof(start));
}
unsigned long cells_used(void)
{
    return start[ROWS];
}

/* Failure here means the loader view or the row index is inconsistent.
 * Capacity is checked before a mutation, so this is never a full sheet. */
static void transfer(unsigned long pos, void *data, unsigned size, int write)
{
    long done;
    if (cmdseg_seek(&group, pos) == 0) {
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

static int size_of(unsigned char *h)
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

static unsigned long locate(int row, int col, unsigned char *h)
{
    unsigned long p = start[row];
    while (p < start[row + 1]) {
        transfer(p, h, REC_HEADER_SIZE, 0);
        if (h[REC_COLUMN] >= col)
            break;
        p += size_of(h);
    }
    return p;
}

static void unpack(unsigned long p, unsigned char *h, Cell *c)
{
    c->col = h[REC_COLUMN];
    c->kind = h[REC_KIND];
    c->state = h[REC_STATE];
    c->value = 0;
    p += REC_HEADER_SIZE;
    if (c->kind != LABEL) {
        transfer(p, &c->value, sizeof(double), 0);
        p += sizeof(double);
    }
    transfer(p, c->text, h[REC_LENGTH], 0);
    c->text[h[REC_LENGTH]] = 0;
}

void cell_get(int row, int col, Cell *c)
{
    unsigned char h[REC_HEADER_SIZE];
    unsigned long p = locate(row, col, h);
    if (p < start[row + 1] && h[REC_COLUMN] == col)
        unpack(p, h, c);
    else {
        memset(c, 0, sizeof(*c));
        c->col = col;
    }
}

int cell_next(int row, unsigned *cursor, Cell *c)
{
    unsigned char h[REC_HEADER_SIZE];
    unsigned long p = start[row] + *cursor;
    if (p >= start[row + 1])
        return 0;
    transfer(p, h, REC_HEADER_SIZE, 0);
    unpack(p, h, c);
    *cursor += size_of(h);
    return 1;
}

void cell_result(int row, unsigned cursor, int state, double value)
{
    unsigned char s = state;
    unsigned long p = start[row] + cursor + REC_STATE;
    transfer(p, &s, 1, 1);
    transfer(p + 1, &value, sizeof(value), 1);
}

/* Source and destination overlap in EXTRA. On growth, copy back to front
 * so the next unread chunk survives; on shrink, copy front to back. */
static void move_tail(unsigned long from, int delta)
{
    unsigned char buf[256];
    unsigned long left = cells_used() - from, p;
    unsigned n;
    while (left) {
        n = left > sizeof(buf) ? sizeof(buf) : (unsigned)left;
        p = delta > 0 ? from + left - n : from;
        transfer(p, buf, n, 0);
        transfer(p + delta, buf, n, 1);
        if (delta < 0)
            from += n;
        left -= n;
    }
}

int cell_put(int row, int col, Cell *c)
{
    unsigned char h[REC_HEADER_SIZE];
    unsigned long p = locate(row, col, h), data;
    int old = 0, size, delta, i;
    if (p < start[row + 1] && h[REC_COLUMN] == col)
        old = size_of(h);
    h[REC_COLUMN] = col;
    h[REC_KIND] = c->kind;
    h[REC_LENGTH] = strlen(c->text);
    h[REC_STATE] = c->state;
    size = c->kind == BLANK ? 0 : size_of(h);
    delta = size - old;
    if (delta > 0 && cells_used() + (unsigned)delta > CELL_BYTES)
        return 0;
    if (delta) {
        move_tail(p + old, delta);
        for (i = row + 1; i <= ROWS; ++i)
            start[i] += delta;
    }
    if (size) {
        transfer(p, h, REC_HEADER_SIZE, 1);
        data = p + REC_HEADER_SIZE;
        if (c->kind != LABEL) {
            transfer(data, &c->value, sizeof(double), 1);
            data += sizeof(double);
        }
        transfer(data, c->text, h[REC_LENGTH], 1);
    }
    return 1;
}

void cells_clear_rect(int row, int col, int rows, int cols)
{
    Cell blank;
    int r, c;
    memset(&blank, 0, sizeof(blank));
    for (r = row; r < row + rows; r++)
        for (c = col; c < col + cols; c++)
            cell_put(r, c, &blank);
}

/* Private rollback image for a failed load. It lives only for that load. */
int cells_backup(int fd)
{
    unsigned char block[256];
    unsigned long p = 0, left = cells_used();
    unsigned n;
    if (write(fd, start, sizeof(start)) != sizeof(start))
        return 0;
    while (left) {
        n = left > sizeof(block) ? sizeof(block) : (unsigned)left;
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
    unsigned long p = 0, left;
    unsigned n;
    if (read(fd, start, sizeof(start)) != sizeof(start))
        return 0;
    left = cells_used();
    if (left > CELL_BYTES)
        return 0;
    while (left) {
        n = left > sizeof(block) ? sizeof(block) : (unsigned)left;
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
    unsigned long pos;
    unsigned char col;
    Cell c;
    for (r = 0; r < ROWS; ++r) {
        cursor = 0;
        for (;;) {
            pos = start[r] + cursor;
            if (!cell_next(r, &cursor, &c))
                break;
            if (c.col >= at) {
                col = c.col + delta;
                transfer(pos, &col, 1, 1);
            }
        }
    }
}

void cells_close_axis(int at, int columns)
{
    int r;
    if (columns)
        shift_columns(at + 1, -1);
    else {
        for (r = at; r < ROWS; ++r)
            start[r] = start[r + 1];
    }
}

/* A structural insert only moves coordinates towards the edge. Check every
 * affected formula and the final packed size before changing any records. */
const char *insert_axis(int at, int columns)
{
    int r, pass, delta;
    unsigned cursor;
    unsigned long bytes = cells_used();
    Cell c;
    char expr[TEXTLEN + 1];
    for (pass = 0; pass < 2; pass++) {
        for (r = 0; r < ROWS; r++) {
            cursor = 0;
            while (cell_next(r, &cursor, &c)) {
                if ((columns && c.col == COLS - 1) || (!columns && r == ROWS - 1))
                    return "Insert would discard an occupied cell";
                if (c.kind == FORMULA) {
                    if (!formula_insert(c.text, expr, at, columns))
                        return "Insert would exceed a formula limit";
                    delta = (int)strlen(expr) - (int)strlen(c.text);
                    if (!pass)
                        bytes += delta;
                    else if (strcmp(expr, c.text)) {
                        strcpy(c.text, expr);
                        cell_put(r, c.col, &c);
                        cursor += delta;
                    }
                }
            }
        }
        if (bytes > CELL_BYTES)
            return "Worksheet full";
    }
    if (columns)
        shift_columns(at, 1);
    else {
        /* Rows carry no stored row number. Duplicating the insertion
         * boundary creates an empty row without moving its successors' data. */
        for (r = ROWS; r > at; r--)
            start[r] = start[r - 1];
    }
    return NULL;
}
