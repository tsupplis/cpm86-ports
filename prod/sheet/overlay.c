#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include "overlay.h"
#include "structur.h"
#include "report.h"

/* Near pointers and the Aztec overlay return register are both 16 bits. */
extern const char *ovloader(const char *name, int op, void *request);

static char drive[3];

static int available(const char *name)
{
    int fd = open(name, O_RDONLY);
    if (fd < 0)
        return 0;
    close(fd);
    return 1;
}

/* The small-model Aztec overlay header is seven little-endian words.
 * Check the declared slot usage and file extent before calling ovloader,
 * which exits on short input. CP/M may pad the last disk record. This
 * checks structure only. All companions must still match the executable. */
static int overlay_available(const char *path)
{
    struct {
        unsigned magic, code_start, code_size, data_start, data_size, bss, entry;
    } h;
    int fd = open(path, O_RDONLY);
    int ok;
    if (fd < 0)
        return 0;
    ok = read(fd, &h, sizeof(h)) == sizeof(h) && h.magic == 0xf2 &&
         h.code_size <= OVCODE && h.data_size <= OVDATA && h.bss <= OVDATA - h.data_size &&
         h.entry >= h.code_start && h.entry - h.code_start < h.code_size &&
         lseek(fd, 0L, SEEK_END) >= (long)sizeof(h) + h.code_size + h.data_size;
    close(fd);
    return ok;
}

/* CP/M supplies no program path. Prefer the current drive. For a command
 * such as B:SHEET B:TEST.SLK, use the explicitly named drive only if it
 * contains the program too. Never follow subsequent worksheet paths. */
void overlay_init(const char *startup)
{
    static char path[] = "A:sheet.cmd";
    const char *colon;
    if (!startup || !(colon = strchr(startup, ':')) || colon == startup)
        return;
    if (available("sheet.cmd") || available("shsylk.ovr"))
        return;
    path[0] = colon[-1];
    if (available(path)) {
        drive[0] = path[0];
        drive[1] = ':';
    }
}

const char *run_overlay(int op, void *request)
{
    const char *name;
    char path[16];
    static char message[40];

    switch (op) {
    case READ_SYLK:
    case WRITE_SYLK:
        name = "shsylk";
        break;
    case PRINT_RANGE:
    case READ_CSV:
    case WRITE_CSV:
    case SET_STYLE:
        name = "shutil";
        break;
    case EDIT_RANGE:
    case FILL_RANGE:
    case INSERT_AXIS:
    case PASTE_RANGE:
        name = "shedit";
        break;
    default:
        return "Unknown overlay operation";
    }
    /* Aztec exits on a missing file. Let the user restore the disk and
     * retry without losing edits. ovloader appends the extension itself. */
    sprintf(path, "%s%s.ovr", drive, name);
    if (!overlay_available(path)) {
        sprintf(message, "Cannot open %s", path);
        return message;
    }
    *strchr(path, '.') = 0;
    return ovloader(path, op, request);
}

const char *structural_edit(const SheetEdit *edit, NumberFormats *formats)
{
    EditRequest r;
    r.edit = edit;
    r.formats = formats;
    return run_overlay(EDIT_RANGE, &r);
}

const char *insert_axis(int at, int columns)
{
    EditRequest r;
    r.top = at;
    r.direction = columns;
    return run_overlay(INSERT_AXIS, &r);
}

const char *format_apply(NumberFormats *formats, int top, int left, int bottom, int right,
                         const char *arg)
{
    StyleRequest r;
    r.formats = formats;
    r.arg = arg;
    r.top = top;
    r.left = left;
    r.bottom = bottom;
    r.right = right;
    return run_overlay(SET_STYLE, &r);
}

const char *fill_range(int top, int left, int bottom, int right, int direction)
{
    EditRequest r;
    r.edit = NULL;
    r.top = top;
    r.left = left;
    r.bottom = bottom;
    r.right = right;
    r.direction = direction;
    return run_overlay(FILL_RANGE, &r);
}

const char *print_range(const char *name, const char *worksheet, const SheetLayout *layout,
                        const NumberFormats *formats, int top, int left, int bottom, int right)
{
    PrintRequest r;
    r.name = name;
    r.worksheet = worksheet;
    r.layout = layout;
    r.formats = formats;
    r.top = top;
    r.left = left;
    r.bottom = bottom;
    r.right = right;
    return run_overlay(PRINT_RANGE, &r);
}
