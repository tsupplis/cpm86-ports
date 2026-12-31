/* Document loading and transactional saving. fsave.h hides the platform. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "fsave.h"
#include "edcore.h"
#include "docfile.h"
#include "profile.h"

#if DOC_NAME != FS_NAME
#error The document and file layers must accept the same names
#endif

/* Private disk state. Stage the input format alongside the new row table so
 * a failed load cannot change how the old file is saved. */
typedef struct {
    int on_disk;    /* the file was loaded or saved, so Save may replace it */
    int eofmark;    /* preserve a final DOS Ctrl-Z */
    int needs_crlf; /* even a clean buffer may need newline conversion */
} file_info;

static file_info current;
static char conflict[FS_NAME]; /* empty unless an overwrite awaits confirmation */

int overwritePending(void) { return conflict[0] != 0; }

void cancelOverwrite(void) { conflict[0] = 0; }

int validName(const char *name) { return fs_valid(name); }

/* The first obstacle a load meets. Each check that fails sets it. */
static const char *open_error;

const char *editorOpenError(void) { return open_error; }

static int refuse(const char *reason)
{
    open_error = reason;
    return 0;
}

static const char noMemory[] = "Not enough memory.";
static const char noAccess[] = "Cannot read the file.";
static const char notText[] = "Not a text file.";
static const char tooLong[] = "A line is too long.";

/* Input line under construction. It can hold MAX_LINE bytes and a CR. */
typedef struct {
    char *text;
    unsigned size, cap;
} line_buffer;

static int addText(line_buffer *line, const char *text, unsigned count)
{
    char *p;
    unsigned cap = line->cap, needed;
    if (count > MAX_LINE + 1U - line->size)
        return refuse(tooLong);
    needed = line->size + count;
    if (needed > cap) {
        if (!cap)
            cap = 128;
        /* Cap the allocation before doubling would overflow a 16-bit count. */
        while (cap < needed)
            cap = cap <= (MAX_LINE + 1U) / 2 ? cap * 2 : MAX_LINE + 1U;
        p = realloc(line->text, cap);
        if (!p)
            return refuse(noMemory);
        line->text = p;
        line->cap = cap;
    }
    memcpy(line->text + line->size, text, count);
    line->size = needed;
    return 1;
}

static int addRow(row_table *doc, line_buffer *line, int eol)
{
    int size = line->size;
    line->size = 0;
    if ((unsigned)size > MAX_LINE)
        return refuse(tooLong);
    if (doc->numrows == editorMaxRows())
        return refuse("Too many lines.");
    return editorInsertRow(doc, doc->numrows, line->text ? line->text : "", size, eol) ||
           refuse(noMemory);
}

/* Convert one block a line at a time. A byte loop is too slow on an 8088.
 * Text ends at Ctrl-Z. The profile decides whether any bytes after it are
 * ignored or reject the file. NUL is never text. */
static int addBlock(row_table *doc, file_info *info, line_buffer *line,
                    const char *block, unsigned count)
{
    const char *end;
    unsigned size, extra = count;
    int eol;
    if (!info->eofmark) {
        end = memchr(block, 26, count);
        extra = 0;
        if (end) {
            info->eofmark = 1;
            size = (unsigned)(end - block);
            extra = count - size - 1;
            count = size;
        }
        if (memchr(block, 0, count))
            return refuse(notText);
    } else
        count = 0;
    if (extra && !TEXT_AFTER_EOF)
        return refuse(notText);
    while (count) {
        end = memchr(block, '\n', count);
        size = end ? (unsigned)(end - block) : count;
        if (!addText(line, block, size))
            return 0;
        if (!end)
            break;
        eol = 1;
        if (line->size && line->text[line->size - 1] == '\r') {
            --line->size;
            eol = 2;
        }
        if (!addRow(doc, line, eol))
            return 0;
        block = end + 1;
        count -= size + 1;
    }
    return 1;
}

static int readDocument(row_table *doc, file_info *info, const char *filename, int allow_new)
{
    char block[512];
    line_buffer line;
    FILE *fp;
    long remaining;
    unsigned count;
    int i, ok = 1;
    memset(&line, 0, sizeof(line));
    if (!*filename)
        return addRow(doc, &line, 0);
    fp = fs_open(filename, &remaining);
    if (!fp) {
        if (errno != ENOENT)
            return refuse(noAccess);
        return allow_new ? addRow(doc, &line, 0) : refuse("File not found.");
    }
    info->on_disk = 1;
    while (ok && remaining != 0) {
        count = sizeof(block);
        if (remaining > 0 && remaining < (long)count)
            count = (unsigned)remaining;
        count = fread(block, 1, count, fp);
        if (!count)
            break;
        if (remaining > 0)
            remaining -= count;
        ok = addBlock(doc, info, &line, block, count);
    }
    if (ok && (remaining > 0 || ferror(fp)))
        ok = refuse(noAccess);
    if (fclose(fp) && ok)
        ok = refuse(noAccess);
    /* Always materialize the EOF row. Its zero-length ending distinguishes
     * a final newline followed by an empty row from an unterminated line. */
    ok = ok && addRow(doc, &line, 0);
    free(line.text);
    for (i = 0; i < doc->numrows; ++i) {
        if (doc->row[i].eol == 1) {
            doc->row[i].eol = 2;
            info->needs_crlf = 1;
        }
    }
    return ok;
}

/* Build a separate row table. Until installation even a partial read
 * leaves the active document, cursor, layout and undo history intact. */
int editorOpen(const char *filename, int allow_new)
{
    row_table doc;
    file_info info;
    cancelOverwrite();
    if (*filename && !validName(filename))
        return refuse("Invalid filename.");
    memset(&doc, 0, sizeof(doc));
    memset(&info, 0, sizeof(info));
    if (!readDocument(&doc, &info, filename, allow_new)) {
        freeRows(&doc);
        return 0;
    }
    installDocument(&doc, filename);
    current = info;
    return 1;
}

/* Recovery files are siblings of the document. Show their short names so
 * both remain visible even on a 40-column display. */
static const char *leaf(const char *path)
{
    const char *name = path;
    while (*path) {
        if (*path == ':' || *path == '\\' || *path == '/')
            name = path + 1;
        ++path;
    }
    return name;
}

/* Consume the open temporary stream. Count precisely the bytes sent to it.
 * A delayed close error is a failed write, so the caller may publish the
 * temporary only on success. */
static int put(FILE *fp, long *written, const char *data, unsigned count)
{
    *written += count;
    return fwrite(data, 1, count, fp) == count;
}

static int writeDocument(FILE *fp, const char *temporary)
{
    int i, ok = 1;
    long written = 0;
    line_view row;
    for (i = 0; i < editorRows() && ok; ++i) {
        row = editorLine(i);
        ok = put(fp, &written, row.chars, row.size) &&
             (!row.eol || put(fp, &written, "\r\n", 2));
    }
    if (ok && (current.eofmark || !fs_exact()))
        ok = put(fp, &written, "\032", 1);
    if (ferror(fp))
        ok = 0;
    if (fclose(fp))
        ok = 0;
    return ok && fs_finish(temporary, written);
}

/* Save replaces the document's own file. Any other existing file needs an
 * immediate retry for the same name as confirmation. */
static int saveFile(const char *name, int save_as)
{
    char temporary[FS_NAME], backup[FS_NAME], notice[80];
    FILE *fp;
    int status, replace;
    replace = (current.on_disk && !save_as) || (overwritePending() && !strcmp(name, conflict));
    cancelOverwrite();
    if (!validName(name))
        return SAVE_OTHER_NAME;
    if (!save_as && !editorState()->dirty && !current.needs_crlf && current.on_disk) {
        editorMessage("No changes.");
        return 1;
    }
    status = fs_create(&fp, temporary, sizeof(temporary), name, replace);
    if (status == SAVE_OK) {
        if (!writeDocument(fp, temporary)) {
            fs_discard(temporary);
            goto write_error;
        }
        status = fs_commit(temporary, name, backup);
        if (status == SAVE_OK) {
            /* The new name becomes current only after the replacement has
             * been installed. */
            current.on_disk = 1;
            current.needs_crlf = 0;
            markSaved(name);
            if (*backup)
                sprintf(notice, "Saved. Previous: %s", leaf(backup));
            else
                strcpy(notice, "Saved.");
            editorMessage(notice);
            return 1;
        }
        if (status == SAVE_ERROR || fs_discard(temporary)) {
            if (*backup)
                sprintf(notice, "Old:%s Edited:%s", leaf(backup), leaf(temporary));
            else
                sprintf(notice, "Save failed. Edited copy: %s", leaf(temporary));
            editorMessage(notice);
            return 0;
        }
    }
    if (status == SAVE_EXISTS) {
        strcpy(conflict, name);
        editorMessage("File exists.");
        return 0;
    }
    if (status == SAVE_NO_PATH)
        return SAVE_OTHER_NAME;
    if (status == SAVE_PROTECTED) {
        editorMessage("Save failed. Destination is protected.");
        return 0;
    }
write_error:
    editorMessage("Save failed. Check the disk, space and permissions.");
    return 0;
}

int editorSave(void) { return saveFile(editorState()->filename, 0); }

int editorSaveAs(const char *name) { return saveFile(name, 1); }
