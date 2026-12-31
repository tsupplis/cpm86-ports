/* Delimited text for SHUTIL. Stream one field at a time: a quoted row can
 * exceed 7 KiB and the stack is shared with the rest of the application. */
#include <ctype.h>
#include <string.h>
#include "overlay.h"

/* Normalize CP/M and Unix text without treating a lone CR inside a field
 * as ordinary data. A bare CR is not a supported record terminator. */
static int next_char(ReadRequest *request)
{
    int ch = sheet_byte(request);
    /* A short final CP/M record can be padded with zeroes instead of
     * Ctrl-Z. Reject a NUL in the data rather than losing the suffix. */
    if (!ch) {
        do {
            ch = sheet_byte(request);
        } while (!ch);
        return ch == EOF ? EOF : 0;
    }
    if (ch == '\r') {
        ch = sheet_byte(request);
        if (ch != '\n')
            return 0;
    }
    return ch == 26 ? EOF : ch;
}

static int separator(int ch, int *delimiter)
{
    if (!*delimiter && (ch == ',' || ch == ';' || ch == '\t'))
        *delimiter = ch;
    return *delimiter && ch == *delimiter;
}

/* Return the separator, newline or EOF following the field. A closing
 * quote must be followed immediately by one of these. Quoted numbers and
 * padded identifiers remain labels. Never interpret input as formulas. */
enum { BAD_FIELD = -2, LONG_FIELD = -3 };

static int read_field(ReadRequest *request, int ch, int *delimiter, Cell *cell)
{
    int quoted = ch == '"', inside = quoted, n = 0;
    char *text = cell->text;
    if (quoted)
        ch = next_char(request);
    for (;;) {
        if (inside && ch == '"') {
            ch = next_char(request);
            if (ch != '"')
                inside = 0;
        }
        if (!inside) {
            if (ch == EOF || ch == '\n' || separator(ch, delimiter))
                break;
            if (quoted || ch == '"')
                return BAD_FIELD;
        }
        if (ch < ' ' && ch != '\t')
            return BAD_FIELD;
        if (n == TEXTLEN)
            return LONG_FIELD;
        text[n++] = ch;
        ch = next_char(request);
    }
    text[n] = 0;
    cell->state = READY;
    cell->kind = n || quoted ? LABEL : BLANK;
    if (!quoted && n && !(text[0] == '0' && isdigit(text[1])) &&
        number(text, &cell->value))
        cell->kind = NUMBER;
    return ch;
}

/* The resident loader owns rollback and publishes the new layout only
 * after the entire input fits. Count empty fields toward the grid limits. */
const char *read_csv(ReadRequest *request)
{
    int delimiter = request->delimiter, row = 0, col, ch = next_char(request);
    Cell cell;
    layout_defaults(request->layout);
    /* An 8-bit label may start with the same bytes as a UTF-8 BOM.
     * Replay the field unless the complete marker is present. */
    if (ch == 0xef) {
        if (sheet_byte(request) != 0xbb || sheet_byte(request) != 0xbf)
            request->next = request->block;
        ch = next_char(request);
    }
    while (ch != EOF) {
        if (row == ROWS)
            return "Too many rows";
        col = 0;
        for (;;) {
            if (col == COLS)
                return "Too many columns";
            ch = read_field(request, ch, &delimiter, &cell);
            if (ch == BAD_FIELD)
                return "Invalid CSV field";
            if (ch == LONG_FIELD)
                return "CSV field too long";
            if (cell.kind != BLANK && !cell_put(row, col, &cell))
                return "Worksheet full";
            ++col;
            if (ch == EOF || ch == '\n')
                break;
            ch = next_char(request);
        }
        ++row;
        if (ch == '\n')
            ch = next_char(request);
    }
    return request->failed ? "Cannot read CSV" : NULL;
}

/* Quote all labels, including numeric-looking text. Double embedded quotes
 * so that Sheet can recover the original cell type and contents. */
static void write_label(FILE *file, const char *text, int formula)
{
    fputc('"', file);
    if (formula)
        fputc('=', file);
    while (*text) {
        if (*text == '"')
            fputc('"', file);
        fputc(*text++, file);
    }
    fputc('"', file);
}

static void write_value(ExportRequest *r, int row, Cell *cell)
{
    char field[MAX_WIDTH + 1], *p;
    FILE *file = r->file;
    if (cell->kind == LABEL)
        write_label(file, cell->text, 0);
    else if (cell->kind == FORMULA && r->mode == CSV_FORMULAS)
        write_label(file, cell->text, 1);
    else if (cell->state != READY) {
        /* Reuse the painter's error spelling without its alignment. */
        format_cell(field, MAX_WIDTH, row, cell->col, r->formats);
        for (p = field; *p == ' '; ++p)
            ;
        fputs(p, file);
    } else if (r->mode == CSV_FORMATTED) {
        format_number(field, MAX_WIDTH - 1, cell->value, format_at(r->formats, row, cell->col));
        fputs(field, file);
    } else if (cell->kind == NUMBER)
        fputs(cell->text, file);
    else
        fprintf(file, "%.15g", cell->value);
}

/* An unmarked export starts at A1. Keep empty rows and columns up to
 * the last occupied coordinates, including gaps in sparse sheets. */
static void used_area(ExportRequest *r)
{
    int row;
    unsigned cursor;
    Cell cell;
    r->left = r->top = r->bottom = 0;
    for (row = 0; row < ROWS; ++row) {
        cursor = 0;
        while (cell_next(row, &cursor, &cell)) {
            r->bottom = row;
            if (cell.col > r->right)
                r->right = cell.col;
        }
    }
}

const char *write_csv(ExportRequest *r)
{
    int row, col, present;
    unsigned cursor;
    Cell cell;
    if (r->right < 0)
        used_area(r);
    if (r->right < 0)
        return NULL;
    for (row = r->top; row <= r->bottom; ++row) {
        cursor = 0;
        present = cell_next(row, &cursor, &cell);
        for (col = r->left; col <= r->right; ++col) {
            if (col != r->left)
                fputc(r->delimiter, r->file);
            while (present && cell.col < col)
                present = cell_next(row, &cursor, &cell);
            if (present && cell.col == col)
                write_value(r, row, &cell);
        }
        fputs("\n", r->file);
        if (ferror(r->file))
            return "Cannot write export";
    }
    return NULL;
}
