/* Paginated CP/M text reports. All intervals below are half-open. */
#include <ctype.h>
#include <string.h>
#include "overlay.h"
#include "fsave.h"

enum { PAGE_WIDTH = 80, PAGE_LINES = 60 };

typedef struct {
    int first, body, limit;
} Axis;

/* Repeat only frozen titles inside the requested rectangle. A selection
 * wholly within the frozen area is valid and produces one heading band. */
static void set_axis(Axis *axis, int first, int last, int frozen)
{
    axis->first = first;
    axis->limit = last + 1;
    axis->body = frozen < first ? first : frozen > last ? last + 1 : frozen;
}

/* Require an actual 8.3 PRN name. CP/M silently truncates long FCB names,
 * and wildcards must never reach the same-drive replacement operation. */
static int report_name(const char *name)
{
    const char *p = strchr(name, '.');
    return fs_valid_name(name) && p && toupper(p[1]) == 'P' &&
           toupper(p[2]) == 'R' && toupper(p[3]) == 'N';
}

static void write_row(FILE *f, int row, const Axis *cols, int first, int end,
                      const SheetLayout *layout, const NumberFormats *formats)
{
    char line[PAGE_WIDTH + 1];
    int c, i, used = 0;
    for (c = cols->first; c < end; ++c) {
        if (c == cols->body && c < first)
            c = first;
        format_cell(line + used, layout->width[c], row, c, formats);
        used += layout->width[c];
    }
    /* A label loaded from SYLK may contain a tab or a printer control.
     * Only the paginator can introduce line breaks and form feeds. */
    for (i = 0; i < used; ++i)
        if ((unsigned char)line[i] < ' ' || line[i] == 127)
            line[i] = ' ';
    while (used && line[used - 1] == ' ')
        --used;
    line[used] = 0;
    fputs(line, f);
    fputs("\n", f);
}

static const char *write_pages(FILE *f, const Axis *rows, const Axis *cols,
                               const SheetLayout *layout, const NumberFormats *formats)
{
    int heading_width = 0, room = PAGE_LINES - (rows->body - rows->first);
    int r, c, top, left, bottom, right, width, first_page = 1;
    for (c = cols->first; c < cols->body; ++c)
        heading_width += layout->width[c];
    if (room < 0 || (!room && rows->body < rows->limit) || heading_width > PAGE_WIDTH)
        return "Selected frozen headings exceed page size";
    top = rows->body;
    do {
        bottom = top + room;
        if (bottom > rows->limit)
            bottom = rows->limit;
        left = cols->body;
        do {
            width = heading_width;
            right = left;
            while (right < cols->limit && width + layout->width[right] <= PAGE_WIDTH)
                width += layout->width[right++];
            if (right == left && left < cols->limit)
                return "Frozen columns leave too little room";
            if (!first_page)
                fputc('\f', f);
            first_page = 0;
            for (r = rows->first; r < rows->body; ++r)
                write_row(f, r, cols, left, right, layout, formats);
            for (r = top; r < bottom; ++r)
                write_row(f, r, cols, left, right, layout, formats);
            if (ferror(f))
                return "Cannot write report";
            left = right;
        } while (left < cols->limit);
        top = bottom;
    } while (top < rows->limit);
    return NULL;
}

static const char *write_report(const char *name, const char *worksheet, const SheetLayout *layout,
                                const NumberFormats *formats, int top, int left, int bottom, int right)
{
    Axis rows, cols;
    FILE *f;
    char tmp[FS_NAME];
    const char *error;
    if (!report_name(name))
        return "Use /print FILE.PRN";
    if (*worksheet && fs_same(name, worksheet))
        return "Choose a report name different from the worksheet";
    set_axis(&rows, top, bottom, layout->frozen_rows);
    set_axis(&cols, left, right, layout->frozen_cols);
    f = fs_create(tmp, sizeof(tmp), name);
    if (!f)
        return "Cannot create report file";
    error = write_pages(f, &rows, &cols, layout, formats);
    if (fclose(f) != 0 && !error)
        error = "Cannot finish report";
    if (error) {
        remove(tmp);
        return error;
    }
    if (fs_commit(tmp, name, NULL, NULL) != 1)
        return "Cannot install report";
    return NULL;
}

const char *ovmain(int op, void *request)
{
    PrintRequest *r = request;
    if (op == READ_CSV)
        return read_csv(request);
    if (op == WRITE_CSV)
        return write_csv(request);
    if (op == SET_STYLE)
        return apply_style(request);
    return write_report(r->name, r->worksheet, r->layout, r->formats,
                        r->top, r->left, r->bottom, r->right);
}
