#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <ctype.h>
#include <string.h>
#include "sheet.h"
#include "sylk.h"
#include "fsave.h"

/* Remember the last successful load or save. The baseline describes the
 * file on disk at that point, even after the in-memory cells are edited. */
static char watched[16], save_error[60];
static file_stamp baseline;

static void write_layout(FILE *f, const SheetLayout *layout)
{
    int first, last;
    fputs("ID;PSHEET2", f);
    if (layout->frozen_rows || layout->frozen_cols)
        fprintf(f, ";ZFREEZE %d %d", layout->frozen_rows, layout->frozen_cols);
    fputc('\n', f);
    for (first = 0; first < COLS; first = last + 1) {
        for (last = first; last + 1 < COLS && layout->width[last + 1] == layout->width[first]; ++last)
            ;
        if (layout->width[first] != DEFAULT_WIDTH)
            fprintf(f, "F;W%d %d %d\n", first + 1, last + 1, layout->width[first]);
    }
}

/* SYLK fixed and percent formats use their native decimal count. For a
 * VisiCalc date, retain the serial and mark the epoch in a Sheet extension.
 * A reader ignoring that field can still recover the original number. */
static void write_style(FILE *f, int style)
{
    if (style == FMT_DATE)
        fputs("FG0G;ZDATE1979\n", f);
    else if (style == FMT_GENERAL)
        fputs("FG0G\n", f);
    else if (style >= FMT_PERCENT)
        fprintf(f, "F%%%dG\n", style - FMT_PERCENT);
    else
        fprintf(f, "FF%dG\n", style - FMT_FIXED);
}

static void write_formats(FILE *f, const NumberFormats *formats)
{
    int r, c;
    for (c = 0; c < COLS; ++c) {
        if (formats->column[c]) {
            fprintf(f, "F;C%d;", c + 1);
            write_style(f, formats->column[c]);
        }
    }
    for (r = 0; r < ROWS; ++r)
        for (c = 0; c < COLS; ++c) {
            if (formats->cell[r][c]) {
                fprintf(f, "F;Y%d;X%d;", r + 1, c + 1);
                write_style(f, formats->cell[r][c]);
            }
        }
}

static int write_cells(FILE *f)
{
    int row;
    unsigned cursor;
    char expr[512], decoded[TEXTLEN + 1], *p;
    Cell c;
    for (row = 0; row < ROWS; row++) {
        cursor = 0;
        while (cell_next(row, &cursor, &c)) {
            fprintf(f, "C;Y%d;X%d;", row + 1, c.col + 1);
            if (c.kind == FORMULA) {
                /* Also try the return trip: an expanded SYLK expression
                 * must still fit a Sheet cell when this file is reopened. */
                if (!formula_syntax(c.text) ||
                    !convert_expr(c.text, expr, sizeof(expr), SYLK_WRITE, row, c.col) ||
                    !convert_expr(expr, decoded, sizeof(decoded), SYLK_READ, row, c.col)) {
                    sprintf(save_error, "Cannot save formula in %c%d", 'A' + c.col, row + 1);
                    return 0;
                }
                fprintf(f, "E%s", expr);
            } else if (c.kind == NUMBER)
                fprintf(f, "K%s", c.text);
            else {
                fputs("K\"", f);
                for (p = c.text; *p; p++) {
                    if (*p == ';' || *p == '"')
                        fputc(*p, f);
                    fputc(*p, f);
                }
                fputc('"', f);
            }
            fputs("\n", f);
        }
    }
    fputs("E\n", f);
    return !ferror(f);
}

const char *save_sheet(char *name, const SheetLayout *layout, const NumberFormats *formats)
{
    char tmp[FS_NAME];
    FILE *f = fs_create(tmp, sizeof(tmp), name);
    int ok;
    file_stamp written;
    const file_stamp *expected = watched[0] && fs_same(name, watched) ? &baseline : NULL;
    if (!f)
        return "Cannot create temporary file";
    save_error[0] = 0;
    write_layout(f, layout);
    write_formats(f, formats);
    ok = write_cells(f);
    if (fclose(f) != 0 || !ok) {
        remove(tmp);
        return save_error[0] ? save_error : "Cannot write worksheet";
    }
    if (!fs_stamp(tmp, &written)) {
        remove(tmp);
        return "Cannot verify worksheet";
    }
    ok = fs_commit(tmp, name, NULL, expected);
    if (ok == FS_CHANGED) {
        remove(tmp);
        return "File changed on disk; save under another name";
    }
    if (ok != 1)
        return "Cannot install worksheet";
    strcpy(watched, name);
    baseline = written;
    return NULL;
}

static int coordinate(char *s, int limit)
{
    int n = 0;
    if (!isdigit(*s))
        return -1;
    while (isdigit(*s)) {
        n = n * 10 + (*s++ - '0');
        if (n > limit)
            return -1;
    }
    return *s ? -1 : n - 1;
}

/* Compact doubled field separators before interpreting the field. */
static char *field(char **next)
{
    char *start = *next, *src = start, *dst = start;
    while (*src) {
        if (*src == ';') {
            src++;
            if (*src != ';')
                break;
        }
        *dst++ = *src++;
    }
    *dst = 0;
    *next = src;
    return start;
}

static int record(char *line, int *row, int *col, int mode)
{
    char *item, *val = NULL, *expr = NULL, *p;
    int n = 0;
    Cell c;
    memset(&c, 0, sizeof(c));
    while (*line) {
        item = field(&line);
        switch (*item) {
        case 'X':
            *col = coordinate(item + 1, COLS);
            break;
        case 'Y':
            *row = coordinate(item + 1, ROWS);
            break;
        case 'K':
            val = item + 1;
            break;
        case 'E':
            expr = item + 1;
            break;
        default:
            return 0;
        }
    }
    if (*row < 0 || *col < 0)
        return 0;
    if (expr) {
        c.kind = FORMULA;
        if (!convert_expr(expr, c.text, sizeof(c.text), mode, *row, *col))
            return 0;
    } else if (val && *val == '"') {
        c.kind = LABEL;
        for (p = val + 1; *p; p++) {
            if (*p == '"') {
                if (!p[1])
                    break;
                if (*++p != '"')
                    return 0;
            }
            if (n == TEXTLEN)
                return 0;
            c.text[n++] = *p;
        }
        if (*p != '"')
            return 0;
    } else if (val && strlen(val) <= TEXTLEN && number(val, &c.value)) {
        c.kind = NUMBER;
        strcpy(c.text, val);
    } else
        return !val;
    return cell_put(*row, *col, &c);
}

/* Ignore optional geometry outside the supported range, including numbers
 * too large for the target int. It must never prevent recovery of cells. */
static int layout_numbers(const char *s, int *values, int count)
{
    int i, n;
    for (i = 0; i < count; ++i) {
        if (i && *s != ' ')
            return 0;
        while (*s == ' ')
            ++s;
        if (!isdigit(*s))
            return 0;
        n = 0;
        while (isdigit(*s)) {
            if (n > 999)
                return 0;
            n = n * 10 + (*s++ - '0');
        }
        values[i] = n;
    }
    return !*s;
}

/* Only interpret the number formats the painter supports. Other formats
 * can still carry X/Y coordinates for the following cell record. */
static int read_style(const char *s)
{
    if (strlen(s) != 3 || !strchr("CDGLRX-", s[2]) || s[1] < '0' || s[1] > '6')
        return FMT_INHERIT;
    if (*s == 'F')
        return FMT_FIXED + s[1] - '0';
    if (*s == '%')
        return FMT_PERCENT + s[1] - '0';
    return *s == 'G' ? FMT_GENERAL : FMT_INHERIT;
}

/* F and C share a current cell. Width ranges do not move it. Keep an
 * invalid coordinate invalid until replaced, so an implicit C cannot
 * accidentally write to the previous cell. */
static void read_format(char *line, SheetLayout *layout, NumberFormats *formats, int *row, int *col)
{
    int v[3], i, style = FMT_INHERIT, date = 0, column = -1, cell = 0;
    char *item;
    while (*line) {
        item = field(&line);
        if (*item == 'X') {
            *col = coordinate(item + 1, COLS);
            cell = 1;
        } else if (*item == 'Y') {
            *row = coordinate(item + 1, ROWS);
            cell = 1;
        } else if (*item == 'C')
            column = coordinate(item + 1, COLS);
        else if (*item == 'F')
            style = read_style(item + 1);
        else if (!strcmp(item, "ZDATE1979"))
            date = 1;
        else if (*item == 'W' && layout_numbers(item + 1, v, 3) && v[0] >= 1 &&
                 v[2] >= MIN_WIDTH && v[2] <= MAX_WIDTH) {
            for (i = v[0]; i <= v[1] && i <= COLS; ++i)
                layout->width[i - 1] = v[2];
        }
    }
    if (date)
        style = FMT_DATE;
    if (style) {
        if (column >= 0)
            formats->column[column] = style;
        else if (cell && *row >= 0 && *col >= 0)
            formats->cell[*row][*col] = style;
    }
}

static const char *read_sheet(char *name, SheetLayout *layout, NumberFormats *formats)
{
    FILE *f = fopen(name, "r");
    char line[600], *end;
    int header = 0, done = 0, row = 0, col = 0, mode = SYLK_READ;
    file_stamp loaded;
    /* Stage the small layout locally. Cells must stream directly into the
     * one EXTRA segment, so load_sheet backs them up before calling here. */
    SheetLayout pending;
    int freeze[2];
    loaded.size = 0;
    loaded.crc = ~0UL;
    if (!f)
        return "Cannot open worksheet";
    /* fgets translates CP/M text line endings. Stamp the original stream
     * with the same block reader that checks the renamed file at commit. */
    if (!fs_count_rest(&loaded, f) || fseek(f, 0L, SEEK_SET) != 0) {
        fclose(f);
        return "Cannot verify worksheet";
    }
    layout_defaults(&pending);
    while (fgets(line, sizeof(line), f)) {
        end = strpbrk(line, "\r\n\032");
        if (end)
            *end = 0;
        else if (!feof(f))
            break;
        if (!header) {
            char *fields = line + 3;
            if (strncmp(line, "ID;", 3))
                break;
            /* Old Sheet saved every coordinate as RnCn, including references
             * that moved on copy. Only its exact producer ID uses that rule. */
            if (!strcmp(field(&fields), "PSHEET"))
                mode = SYLK_READ_LEGACY;
            while (*fields) {
                char *item = field(&fields);
                if (!strncmp(item, "ZFREEZE ", 8) && layout_numbers(item + 8, freeze, 2) &&
                    freeze[0] < ROWS && freeze[1] < COLS) {
                    pending.frozen_rows = freeze[0];
                    pending.frozen_cols = freeze[1];
                }
            }
            header = 1;
        } else if (!strcmp(line, "E")) {
            done = 1;
            break;
        } else if (!strncmp(line, "C;", 2)) {
            if (!record(line + 2, &row, &col, mode))
                break;
        } else if (!strncmp(line, "F;", 2)) {
            read_format(line + 2, &pending, formats, &row, &col);
        } else if (strncmp(line, "B;", 2) && strncmp(line, "P;", 2))
            break;
    }
    if (ferror(f))
        done = 0;
    fclose(f);
    if (!done) {
        cells_clear();
        return "Invalid or unsupported SYLK worksheet";
    }
    strcpy(watched, name);
    *layout = pending;
    baseline = loaded;
    recalc();
    return NULL;
}

static const char *load_cells(char *name, SheetLayout *layout, NumberFormats *formats)
{
    FILE *f;
    char tmp[FS_NAME];
    const char *error;
    int ok, fd;
    if (!cells_used())
        return read_sheet(name, layout, formats);
    f = fs_create(tmp, sizeof(tmp), name);
    if (!f)
        return "Cannot reserve rollback file";
    if (fclose(f) != 0 || (fd = open(tmp, O_WRONLY)) < 0) {
        remove(tmp);
        return "Cannot open rollback file";
    }
    ok = cells_backup(fd);
    if (close(fd) != 0 || !ok) {
        remove(tmp);
        return "Cannot back up worksheet";
    }
    cells_clear();
    error = read_sheet(name, layout, formats);
    if (error) {
        fd = open(tmp, O_RDONLY);
        ok = fd >= 0 && cells_restore(fd);
        if (fd >= 0)
            close(fd);
        if (!ok) {
            cells_clear();
            fprintf(stderr, "Rollback file retained at %s\n", tmp);
            return "Restore failed; reopen the last saved worksheet";
        }
    }
    remove(tmp);
    return error;
}

/* Keep the active formats available if a load fails, even on an empty
 * worksheet with styled blank cells. Stage them off the 16-bit stack. */
const char *load_sheet(char *name, SheetLayout *layout, NumberFormats *formats)
{
    NumberFormats *pending = calloc(1, sizeof(NumberFormats));
    const char *error;
    if (!pending)
        return "Cannot reserve worksheet formats";
    error = load_cells(name, layout, pending);
    if (!error)
        memcpy(formats, pending, sizeof(NumberFormats));
    free(pending);
    return error;
}
