#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include "sheet.h"
#include "sylk.h"
#include "fsave.h"
#include "overlay.h"

#define TEXT_END 26 /* CP/M pads the last record of a text file. */

/* Remember the last successful load or save. The baseline describes the
 * file on disk at that point, even after the in-memory cells are edited. */
static char watched[16];
static file_stamp baseline;

/* Only the extension selects an interchange format. Preserve the user's
 * spelling and drive prefix when deriving the native worksheet name. */
static int text_type(const char *name)
{
    const char *ext = strchr(name, '.');
    if (!ext || strlen(ext) != 4 || toupper(ext[2]) != 'S' || toupper(ext[3]) != 'V')
        return 0;
    if (toupper(ext[1]) == 'C')
        return ',';
    return toupper(ext[1]) == 'T' ? '\t' : 0;
}

/* The command editor supplies a writable, space-separated argument.
 * Only option names are folded. File names never contain spaces. */
static char *options(char *arg)
{
    char *p = strchr(arg, ' '), *start;
    if (!p)
        return NULL;
    *p++ = 0;
    while (*p == ' ')
        ++p;
    start = p;
    while (*p) {
        *p = tolower(*p);
        ++p;
    }
    return start;
}

static int delimiter_option(const char *option)
{
    if (!strcmp(option, "comma"))
        return ',';
    if (!strcmp(option, "semicolon"))
        return ';';
    if (!strcmp(option, "tab"))
        return '\t';
    return 0;
}

int install_file(const char *tmp, const char *name, const file_stamp *expected)
{
    char backup[FS_NAME];
    int ok = fs_commit(tmp, name, expected, backup);
    if (*backup)
        fprintf(stderr, "%s retained at %s\n", ok == 1 ? "Backup" : "Previous file", backup);
    if (!ok)
        fprintf(stderr, "Replacement retained at %s\n", tmp);
    return ok;
}

/* Exports are independent snapshots. Never publish a worksheet name,
 * change its disk stamp or clear the application's dirty flag here. */
const char *export_sheet(char *arg, const NumberFormats *formats,
                         int top, int left, int bottom, int right)
{
    char tmp[FS_NAME], *option = options(arg), *next;
    const char *error;
    ExportRequest request;
    int delimiter = text_type(arg);
    if (!delimiter || !fs_valid_name(arg))
        return "Use /export FILE.CSV or FILE.TSV";
    request.mode = CSV_VALUES;
    request.delimiter = delimiter;
    while (option && *option) {
        next = options(option);
        if (!strcmp(option, "formulas"))
            request.mode = CSV_FORMULAS;
        else if (!strcmp(option, "formatted"))
            request.mode = CSV_FORMATTED;
        else if (!strcmp(option, "values"))
            request.mode = CSV_VALUES;
        else if ((delimiter = delimiter_option(option)) != 0)
            request.delimiter = delimiter;
        else
            return "Use values/formulas/formatted or comma/semicolon/tab";
        option = next;
    }
    request.formats = formats;
    request.top = top;
    request.left = left;
    request.bottom = bottom;
    request.right = right;
    request.file = fs_create(tmp, sizeof(tmp), arg);
    if (!request.file)
        return "Cannot create export file";
    error = run_overlay(WRITE_CSV, &request);
    if (fclose(request.file) != 0 || error) {
        remove(tmp);
        return error ? error : "Cannot finish export";
    }
    if (install_file(tmp, arg, NULL) != 1)
        return "Cannot install export";
    return NULL;
}

const char *save_sheet(char *name, const SheetLayout *layout, const NumberFormats *formats)
{
    char tmp[FS_NAME];
    FILE *f;
    int ok;
    WriteRequest request;
    const char *error;
    file_stamp written;
    const file_stamp *expected = NULL;
    if (text_type(name))
        return "Use /save FILE.SLK or /export";
    /* An import has no native version to replace. Until the first save
     * succeeds, require a new destination even for an explicit Save As. */
    if (baseline.size < 0 || (watched[0] && fs_same(name, watched)))
        expected = &baseline;
    f = fs_create(tmp, sizeof(tmp), name);
    if (!f)
        return "Cannot create temporary file";
    request.file = f;
    request.layout = layout;
    request.formats = formats;
    error = run_overlay(WRITE_SYLK, &request);
    if (fclose(f) != 0 || error) {
        remove(tmp);
        return error ? error : "Cannot write worksheet";
    }
    if (!fs_stamp(tmp, &written)) {
        remove(tmp);
        return "Cannot verify worksheet";
    }
    ok = install_file(tmp, name, expected);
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

static const char *read_sheet(char *name, SheetLayout *layout, NumberFormats *formats,
                              int delimiter)
{
    FILE *f = fopen(name, "r");
    ReadRequest request;
    const char *error;
    /* Stage the small layout locally. Cells must stream directly into the
     * one EXTRA segment, so load_sheet backs them up before calling here. */
    SheetLayout pending;
    if (!f)
        return "Cannot open worksheet";
    request.file = f;
    request.layout = &pending;
    request.formats = formats;
    request.delimiter = delimiter < 0 ? 0 : delimiter;
    request.next = request.end = request.block;
    request.failed = 0;
    request.stamp.size = 0;
    request.stamp.crc = ~0UL;
    error = run_overlay(delimiter ? READ_CSV : READ_SYLK, &request);
    /* The stamp must cover the padding after the last line as well. */
    if (!error && !delimiter && !fs_count_file(&request.stamp, f))
        error = "Cannot verify worksheet";
    fclose(f);
    if (error) {
        cells_clear();
        return error;
    }
    if (delimiter) {
        strcpy(strchr(name, '.') + 1, "SLK");
        request.stamp.size = -1;
    }
    strcpy(watched, name);
    *layout = pending;
    baseline = request.stamp;
    recalc();
    return NULL;
}

static const char *load_cells(char *name, SheetLayout *layout, NumberFormats *formats,
                              int delimiter)
{
    FILE *f;
    char tmp[FS_NAME];
    const char *error;
    int ok, fd;
    if (!cells_used())
        return read_sheet(name, layout, formats, delimiter);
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
    error = read_sheet(name, layout, formats, delimiter);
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
    char *option = options(name);
    int delimiter = text_type(name);
    NumberFormats *pending;
    const char *error;
    if (strlen(name) >= sizeof(watched) || !fs_valid_name(name))
        return "Use /load FILE.SLK, FILE.CSV or FILE.TSV";
    if (option) {
        if (!delimiter || !(delimiter = delimiter_option(option)))
            return "Use comma, semicolon or tab with CSV or TSV";
    } else if (delimiter == ',')
        delimiter = -1; /* CSV auto-detection. Zero denotes native SYLK. */
    pending = calloc(1, sizeof(NumberFormats));
    if (!pending)
        return "Cannot reserve worksheet formats";
    error = load_cells(name, layout, pending, delimiter);
    if (!error)
        memcpy(formats, pending, sizeof(NumberFormats));
    free(pending);
    return error;
}

/* The Aztec linker resolves overlay library calls through the root. The
 * loaders bypass the stream buffer: one pass both parses and stamps the file. */
static int refill(ReadRequest *request)
{
    int size = read(fileno(request->file), request->block, sizeof(request->block));
    if (size <= 0) {
        request->failed = size < 0;
        return 0;
    }
    fs_count(&request->stamp, request->block, size);
    request->next = request->block;
    request->end = request->block + size;
    return 1;
}

int sheet_byte(ReadRequest *request)
{
    if (request->next == request->end && !refill(request))
        return EOF;
    return *request->next++ & 255;
}

int sheet_line(char *line, int capacity, ReadRequest *request)
{
    register char *from = request->next, *to = line;
    char *limit = line + capacity - 1;
    int ch;
    for (;;) {
        if (from == request->end) {
            if (!refill(request))
                break;
            from = request->next;
        }
        ch = *from++;
        if (ch == '\n') {
            *to = 0;
            request->next = from;
            return 1;
        }
        if (ch == TEXT_END) {
            /* Report the end again on the next call. */
            --from;
            break;
        }
        if (ch == '\r' || !ch)
            continue;
        if (to == limit)
            return 0;
        *to++ = ch;
    }
    *to = 0;
    request->next = from;
    return to != line;
}
