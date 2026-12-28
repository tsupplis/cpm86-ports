/* Document loading and transactional saving for EDIX. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include "fsave.h"
#include "editor.h"

/* Private disk state. Stage the input format and fingerprint alongside the
 * new row table so a failed load cannot change how the old file is saved. */
typedef struct {
    file_stamp saved; /* includes any tail after Ctrl-Z, or size -1 if absent */
    int eofmark;      /* preserve a final DOS Ctrl-Z */
    int needs_crlf;   /* even a clean buffer may need newline conversion */
} file_info;

static file_info current;
static char conflict[FS_NAME]; /* empty unless an overwrite awaits confirmation */

int overwritePending(void) { return conflict[0] != 0; }

void cancelOverwrite(void) { conflict[0] = 0; }

static const char *ending(int eol) { return eol == 2 ? "\r\n" : "\n"; }

/* The diagnostic build substitutes a reader that injects a stream error. */
#ifdef TEST
int t_get(FILE *stream);
int t_error(FILE *stream);
#define READ_BYTE t_get
#define READ_ERROR t_error
#else
#define READ_BYTE(stream) getc(stream)
#define READ_ERROR(stream) ferror(stream)
#endif

/* Stop text at Ctrl-Z or the recorded byte length. Fingerprint trailing
 * bytes too, so external changes past the marker are detected on save. */
static int readDocument(row_table *doc, file_info *info, const char *filename, int allow_new)
{
    FILE *fp;
    char *line = NULL, *p;
    unsigned cap = 0;
    int len = 0, c, ok = 1, eol;
    long remaining;
    info->saved.size = -1;
    if (!*filename)
        return editorInsertRow(doc, 0, "", 0, 0);
    fp = fopen(filename, "r");
    if (!fp)
        return allow_new && errno == ENOENT && editorInsertRow(doc, 0, "", 0, 0);
    if (!fs_length(filename, &remaining)) {
        fclose(fp);
        return 0;
    }
    info->saved.size = 0;
    info->saved.crc = ~0UL;
    while (remaining != 0 && (c = READ_BYTE(fp)) != EOF) {
        char byte = c;
        fs_count(&info->saved, &byte, 1);
        if (remaining > 0)
            --remaining;
        if (c == 26) {
            info->eofmark = 1;
            ok = fs_tail(&info->saved, fp, remaining);
            remaining = 0;
            break;
        }
        if (!c) {
            ok = 0;
            break;
        }
        if (c == '\n') {
            eol = len && line[len - 1] == '\r' ? 2 : 1;
            if (eol == 2)
                len--;
            if (len > MAX_LINE || !editorInsertRow(doc, doc->numrows, line ? line : "", len, eol)) {
                ok = 0;
                break;
            }
            len = 0;
        } else {
            if (len == MAX_LINE + 1) {
                ok = 0;
                break;
            }
            if ((unsigned)len == cap) {
                /* Allow one extra byte for a possible CR before LF. Cap the
                 * allocation before doubling would overflow a 16-bit count. */
                if (!cap)
                    cap = 128;
                else if (cap <= (MAX_LINE + 1U) / 2)
                    cap *= 2;
                else
                    cap = MAX_LINE + 1U;
                p = realloc(line, cap);
                if (!p) {
                    ok = 0;
                    break;
                }
                line = p;
            }
            line[len++] = (char)c;
        }
    }
    if (remaining > 0 || READ_ERROR(fp))
        ok = 0;
    if (fclose(fp))
        ok = 0;
    /* Always materialize the EOF row. Its zero-length ending distinguishes
     * a final newline followed by an empty row from an unterminated line. */
    if (ok)
        ok = len <= MAX_LINE && editorInsertRow(doc, doc->numrows, line ? line : "", len, 0);
    if (ok) {
        int i;
        for (i = 0; i < doc->numrows; ++i) {
            if (doc->row[i].eol == 1) {
                doc->row[i].eol = 2;
                info->needs_crlf = 1;
            }
        }
    }
    free(line);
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
        return 0;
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

/* Recovery copies are created on the destination drive and user area.
 * Its leaf name leaves room in the status row for the confirmation key. */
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

/* Close the temporary before setting its final byte count. Both steps
 * must succeed before the replacement can be published. */
static int writeDocument(FILE *fp, const char *temporary)
{
    int i, ok = 1;
    long bytes = 0;
    line_view row;
    for (i = 0; i < editorRows() && ok; ++i) {
        row = editorLine(i);
        ok = fwrite(row.chars, 1, row.size, fp) == (unsigned)row.size;
        if (ok && row.eol)
            ok = fwrite(ending(row.eol), 1, row.eol, fp) == row.eol;
        bytes += (long)row.size + row.eol;
    }
    /* Legacy readers need a text terminator in the final physical record. */
    if (ok && (current.eofmark || !fs_exact())) {
        if (putc(26, fp) == EOF)
            ok = 0;
        ++bytes;
    }
    if (ferror(fp))
        ok = 0;
    if (fclose(fp))
        ok = 0;
    return ok && fs_setlength(temporary, bytes);
}

/* Save As expects an absent file on the first attempt. Only an immediate
 * retry for the same name can authorize replacing the observed version. */
static int saveFile(const char *name, int save_as)
{
    static const file_stamp absent = {-1L, 0UL};
    static file_stamp observed;
    char temporary[FS_NAME], notice[80];
    file_stamp written;
    save_result result;
    const file_stamp *expected = &current.saved;
    FILE *fp;
    int status;
    if (save_as)
        expected = &absent;
    if (overwritePending() && !strcmp(name, conflict))
        expected = &observed;
    cancelOverwrite();
    if (!validName(name))
        return SAVE_OTHER_NAME;
    if (!save_as && !editorState()->dirty && !current.needs_crlf && current.saved.size >= 0) {
        editorMessage("No changes.");
        return 1;
    }
    fp = fs_create(temporary, sizeof(temporary), name);
    if (!fp) {
        status = errno == ENOENT ? SAVE_OTHER_NAME : 0;
        editorMessage("Cannot create temporary file.");
        return status;
    }
    if (!writeDocument(fp, temporary)) {
        unlink(temporary);
        editorMessage("Save failed writing temporary file.");
        return 0;
    }
    /* Include physical padding on record-only CP/M. A fingerprint
     * failure leaves the completed edit under its temporary name. */
    result.backup[0] = 0;
    status = fs_stamp(temporary, &written)
                 ? fs_commit(temporary, name, NULL, expected, &result)
                 : 0;
    if (status == FS_CHANGED) {
        observed = result.observed;
        strcpy(conflict, name);
        sprintf(notice, "Disk file changed. Copy: %s.", leaf(temporary));
        editorMessage(notice);
        return 0;
    }
    if (!status) {
        if (result.backup[0])
            sprintf(notice, "Old:%s Edited:%s", leaf(result.backup), leaf(temporary));
        else
            sprintf(notice, "Save failed. Edited copy: %s", leaf(temporary));
        editorMessage(notice);
        return 0;
    }
    current.saved = written;
    current.needs_crlf = 0;
    markSaved(name);
    if (result.backup[0])
        sprintf(notice, "Saved. Previous: %s", leaf(result.backup));
    else
        strcpy(notice, "Saved.");
    editorMessage(notice);
    return 1;
}

int editorSave(void) { return saveFile(editorState()->filename, 0); }

int editorSaveAs(char *name) { return saveFile(name, 1); }
