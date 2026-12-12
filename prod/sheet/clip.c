#include <stdlib.h>
#include <string.h>
#include "sheet.h"
#include "formula.h"
#include "clip.h"

/* Store only occupied cells, with offsets relative to the selection's top
 * left. The saved width and height also describe the blank part of a range,
 * so pasting an empty source cell can clear a populated destination. */
typedef struct Item {
    struct Item *next;
    int row;
    Cell cell;
} Item;

static Item *items;
static int height, width, origin_r, origin_c, moving;

static void release(Item *list)
{
    Item *next;
    while (list) {
        next = list->next;
        free(list);
        list = next;
    }
}

void clip_close(void)
{
    release(items);
    items = NULL;
    height = 0;
}

static void clear_rect(int row, int col, int rows, int cols)
{
    Cell blank;
    int r, c;
    memset(&blank, 0, sizeof(blank));
    for (r = row; r < row + rows; r++)
        for (c = col; c < col + cols; c++)
            cell_put(r, c, &blank);
}

const char *clip_take(int top, int left, int bottom, int right, int cut)
{
    Item *fresh = NULL, *item;
    unsigned cursor;
    Cell cell;
    int r;
    for (r = top; r <= bottom; r++) {
        cursor = 0;
        while (cell_next(r, &cursor, &cell)) {
            if (cell.col < left || cell.col > right)
                continue;
            item = malloc(sizeof(Item));
            if (!item) {
                release(fresh);
                return "Clipboard memory full";
            }
            item->next = fresh;
            item->row = r - top;
            item->cell = cell;
            item->cell.col -= left;
            fresh = item;
        }
    }
    /* Publish the snapshot only after the last allocation succeeds. Until
     * here, both the old clipboard and the source of a cut are intact. */
    clip_close();
    items = fresh;
    origin_r = top;
    origin_c = left;
    height = bottom - top + 1;
    width = right - left + 1;
    moving = cut;
    if (cut)
        clear_rect(top, left, height, width);
    return NULL;
}

static int pasted_cell(Item *item, Cell *cell, int row, int col)
{
    *cell = item->cell;
    return moving || cell->kind != FORMULA ||
           relocate(item->cell.text, cell->text, row - origin_r, col - origin_c, 0, 0);
}

const char *clip_paste(int row, int col)
{
    Item *item;
    Cell cell;
    unsigned cursor;
    unsigned long bytes = cells_used();
    int r;
    if (!height)
        return "Clipboard empty";
    if (row + height > ROWS || col + width > COLS)
        return "Range exceeds worksheet";
    /* Budget the final rectangle before clearing it. A translated reference
     * such as A9 -> A10 can increase the packed size of a copied formula. */
    for (r = row; r < row + height; r++) {
        cursor = 0;
        while (cell_next(r, &cursor, &cell))
            if (cell.col >= col && cell.col < col + width)
                bytes -= cell_bytes(&cell);
    }
    for (item = items; item; item = item->next) {
        if (!pasted_cell(item, &cell, row, col))
            return "Formula exceeds paste limits";
        bytes += cell_bytes(&cell);
    }
    if (bytes > CELL_BYTES)
        return "Worksheet full";
    /* Remove overwritten records first so intermediate sizes also fit. */
    clear_rect(row, col, height, width);
    for (item = items; item; item = item->next) {
        pasted_cell(item, &cell, row, col);
        cell_put(row + item->row, col + cell.col, &cell);
    }
    return NULL;
}
