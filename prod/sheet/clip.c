#include <stdlib.h>
#include <string.h>
#include "sheet.h"
#include "overlay.h"
#include "clip.h"

/* Store only occupied cells, with offsets relative to the selection's top
 * left. The saved width and height also describe the blank part of a range,
 * so pasting an empty source cell can clear a populated destination. */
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
            item = malloc(sizeof(Item) + strlen(cell.text) + 1);
            if (!item) {
                release(fresh);
                return "Clipboard memory full";
            }
            item->next = fresh;
            item->row = r - top;
            item->col = cell.col - left;
            item->kind = cell.kind;
            item->state = cell.state;
            item->value = cell.value;
            strcpy((char *)(item + 1), cell.text);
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
        cells_clear_rect(top, left, height, width);
    return NULL;
}

/* The list stays resident. Paste borrows it only for this call. */
const char *clip_paste(int row, int col)
{
    PasteRequest r;
    if (!height)
        return "Clipboard empty";
    r.items = items;
    r.height = height;
    r.width = width;
    r.row = row;
    r.col = col;
    r.dr = row - origin_r;
    r.dc = col - origin_c;
    r.moving = moving;
    return run_overlay(PASTE_RANGE, &r);
}
