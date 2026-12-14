#include <string.h>
#include "overlay.h"

static int pasted_cell(Item *item, Cell *cell, const PasteRequest *request)
{
    const char *text = (const char *)(item + 1);
    cell->col = item->col;
    cell->kind = item->kind;
    cell->state = item->state;
    cell->value = item->value;
    if (!request->moving && cell->kind == FORMULA)
        return formula_copy(text, cell->text, request->dr, request->dc);
    strcpy(cell->text, text);
    return 1;
}

const char *apply_paste(const PasteRequest *request)
{
    Item *item;
    int row = request->row, col = request->col;
    int height = request->height, width = request->width;
    Cell cell;
    unsigned cursor;
    unsigned long bytes = cells_used();
    int r;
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
    for (item = request->items; item; item = item->next) {
        if (!pasted_cell(item, &cell, request))
            return "Formula exceeds paste limits";
        bytes += cell_bytes(&cell);
    }
    if (bytes > CELL_BYTES)
        return "Worksheet full";
    /* Remove overwritten records first so intermediate sizes also fit. */
    cells_clear_rect(row, col, height, width);
    for (item = request->items; item; item = item->next) {
        pasted_cell(item, &cell, request);
        cell_put(row + item->row, col + cell.col, &cell);
    }
    return NULL;
}
