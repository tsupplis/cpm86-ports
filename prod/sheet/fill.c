/* Range fill reads one source cell at a time from the selected edge.
 * Every destination is translated from that original, including at the
 * far end of a fill. The source edge is outside the write rectangle. */
#include "sheet.h"
#include "formula.h"

/* dr/dc is one step down or right. With a byte budget, validate and
 * measure replacements. After validation, write the same translations
 * into the cleared destinations. Neither pass needs a clipboard snapshot. */
static int fill_line(int row, int col, int dr, int dc, int count, unsigned long *bytes)
{
    Cell source, copy, old;
    int i, r, c;
    cell_get(row, col, &source);
    copy = source;
    for (i = 1; i <= count; ++i) {
        r = row + i * dr;
        c = col + i * dc;
        if (source.kind == FORMULA && !formula_copy(source.text, copy.text, r - row, c - col))
            return 0;
        if (bytes) {
            cell_get(r, c, &old);
            *bytes -= cell_bytes(&old);
            *bytes += cell_bytes(&copy);
        } else if (copy.kind != BLANK)
            cell_put(r, c, &copy);
    }
    return 1;
}

static int fill_lines(int top, int left, int bottom, int right, int direction, unsigned long *bytes)
{
    int row, col;
    if (direction == FILL_DOWN) {
        for (col = left; col <= right; ++col)
            if (!fill_line(top, col, 1, 0, bottom - top, bytes))
                return 0;
    } else {
        for (row = top; row <= bottom; ++row)
            if (!fill_line(row, left, 0, 1, right - left, bytes))
                return 0;
    }
    return 1;
}

const char *fill_range(int top, int left, int bottom, int right, int direction)
{
    unsigned long bytes = cells_used();
    if (direction == FILL_DOWN && top == bottom)
        return "Select at least two rows";
    if (direction == FILL_RIGHT && left == right)
        return "Select at least two columns";
    if (!fill_lines(top, left, bottom, right, direction, &bytes))
        return "Formula exceeds fill limits";
    if (bytes > CELL_BYTES)
        return "Worksheet full";

    /* Free all old destinations first. This guarantees that even a growing
     * first copy fits when later replacements shrink. The source edge is
     * intact, so repeating the translations is deterministic. */
    if (direction == FILL_DOWN)
        cells_clear_rect(top + 1, left, bottom - top, right - left + 1);
    else
        cells_clear_rect(top, left + 1, bottom - top + 1, right - left);
    fill_lines(top, left, bottom, right, direction, NULL);
    return NULL;
}
