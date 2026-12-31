#ifndef OVERLAY_H
#define OVERLAY_H

#include "format.h"
#include "fsave.h"
#include "formula.h"

/* Each operation runs to completion in the single Aztec overlay slot.
 * Only resident code dispatches. An overlay cannot switch to another. */
enum {
    READ_SYLK, WRITE_SYLK,
    EDIT_RANGE, FILL_RANGE, INSERT_AXIS, PASTE_RANGE,
    PRINT_RANGE, SET_STYLE, READ_CSV, WRITE_CSV
};

typedef struct Item {
    struct Item *next;
    int row, col, kind, state;
    double value;
    /* The NUL-terminated entry follows this header in the same allocation.
     * Short entries leave room for the second format table during a load. */
} Item;

typedef struct {
    Item *items;
    int height, width, row, col, dr, dc, moving;
} PasteRequest;

typedef struct {
    NumberFormats *formats;
    const char *arg;
    int top, left, bottom, right;
} StyleRequest;

typedef struct {
    FILE *file;
    SheetLayout *layout;
    NumberFormats *formats;
    int delimiter; /* zero selects the first unquoted separator */
    /* State of the resident readers. Stamp covers the blocks read so far.
     * Failed distinguishes a read error from the end of the file. */
    file_stamp stamp;
    int failed;
    char block[512], *next, *end;
} ReadRequest;

enum { CSV_VALUES, CSV_FORMULAS, CSV_FORMATTED };
typedef struct {
    FILE *file;
    const NumberFormats *formats;
    int top, left, bottom, right; /* negative right selects the used area */
    int delimiter, mode;
} ExportRequest;

typedef struct {
    FILE *file;
    const SheetLayout *layout;
    const NumberFormats *formats;
} WriteRequest;

typedef struct {
    const SheetEdit *edit;
    NumberFormats *formats;
    int top, left, bottom, right, direction;
} EditRequest;

typedef struct {
    const char *name, *worksheet;
    const SheetLayout *layout;
    const NumberFormats *formats;
    int top, left, bottom, right;
} PrintRequest;

/* Overlay implementations. Resident callers use the public command APIs. */
const char *apply_edit(const SheetEdit *edit, NumberFormats *formats);
const char *apply_fill(int top, int left, int bottom, int right, int direction);
const char *apply_insert(int at, int columns);
const char *apply_paste(const PasteRequest *request);
const char *apply_style(StyleRequest *request);
const char *read_csv(ReadRequest *request);
const char *write_csv(ExportRequest *request);
const char *write_sylk(WriteRequest *request);

void overlay_init(const char *startup);
/* Requests and buffers belong to the caller. Consume a returned diagnostic
 * before the next dispatch replaces the overlay data. */
const char *run_overlay(int op, void *request);

/* Read the next byte unchanged, or return EOF. The first block stays in
 * place until 512 bytes are consumed. */
int sheet_byte(ReadRequest *request);
/* Read the next text line, without its ending, from the unread stream of the
 * request. Return zero at the end, on an error or if the line is too long. */
int sheet_line(char *line, int capacity, ReadRequest *request);
#endif
