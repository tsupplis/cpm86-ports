/* Document loading and transactional saving for EDIX. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <cpm.h>
#include "fsave.h"
#include "screen.h"

#include "editor.h"

/* Aztec accepts [user/][drive:]name. A slash elsewhere is not a path
 * separator. Check the user range before Aztec packs it into one byte. */
int validName(const char *name)
{
    unsigned char fcb[36];
    const char *slash, *p;
    int user = 0;

    if (!*name || strlen(name) >= FS_NAME || strpbrk(name, "*?\""))
        return 0;
    slash = strchr(name, '/');
    if (!slash)
        return 1;
    for (p = name; *p >= '0' && *p <= '9'; ++p) {
        user = user * 10 + (*p - '0');
        if (user > 15)
            return 0;
    }
    if (p == name || p != slash || !slash[1] || strchr(slash + 1, '/'))
        return 0;
    return fcbinit((char *)name, fcb) == user && fcb[1] != ' ';
}

static const char *ending(int eol) { return eol == 2 ? "\r\n" : "\n"; }

/* The diagnostic build substitutes a reader that injects a stream error. */
#ifndef READ_BYTE
#define READ_BYTE(stream) getc(stream)
#endif

/* Stop text at Ctrl-Z or the recorded byte length. Fingerprint trailing
 * bytes too, so external changes past the marker are detected on save. */
int editorOpen(char *filename, int allow_new)
{
    FILE *fp;
    char *line = NULL, *p;
    unsigned cap = 0;
    int len = 0, c, ok = 1, eol;
    long remaining;
    strcpy(E.filename, filename);
    E.saved.size = -1;
    if (!*filename)
        return editorInsertRow(0, "", 0, 0);
    fp = fopen(filename, "r");
    if (!fp)
        return allow_new && errno == ENOENT && editorInsertRow(0, "", 0, 0);
    if (!fs_length(filename, &remaining)) {
        fclose(fp);
        return 0;
    }
    E.saved.size = 0;
    E.saved.crc = ~0UL;
    while (remaining != 0 && (c = READ_BYTE(fp)) != EOF) {
        char byte = c;
        fs_count(&E.saved, &byte, 1);
        if (remaining > 0)
            --remaining;
        if (c == 26) {
            E.eofmark = 1;
            ok = fs_tail(&E.saved, fp, remaining);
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
            if (len > MAX_LINE || !editorInsertRow(E.numrows, line ? line : "", len, eol)) {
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
    if (remaining > 0 || ferror(fp))
        ok = 0;
    if (fclose(fp))
        ok = 0;
    /* Always materialize the EOF row. Its zero-length ending distinguishes
     * a final newline followed by an empty row from an unterminated line. */
    if (ok)
        ok = len <= MAX_LINE && editorInsertRow(E.numrows, line ? line : "", len, 0);
    if (ok) {
        int i;
        for (i = 0; i < E.numrows; ++i) {
            if (E.row[i].eol == 1) {
                E.row[i].eol = 2;
                E.needs_crlf = 1;
            }
        }
    }
    free(line);
    return ok;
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

/* The buffer becomes clean only after the temporary has been closed and
 * installed. Until then E.saved still describes the previous disk version. */
int editorSave(void)
{
    char temporary[FS_NAME];
    file_stamp written;
    /* A retry authorizes only the version seen at the conflict. Consume
     * that authorization here so another disk change needs fresh consent. */
    const file_stamp *expected = E.confirm_save ? &E.observed : &E.saved;
    FILE *fp;
    int i, status, ok = 1;
    long bytes = 0;
    E.confirm_save = 0;
    if (!E.dirty && !E.needs_crlf && E.saved.size >= 0) {
        strcpy(E.message, "No changes.");
        return 1;
    }
    fp = fs_create(temporary, sizeof(temporary), E.filename);
    if (!fp) {
        strcpy(E.message, "Cannot create temporary file.");
        return errno == ENOENT ? SAVE_OTHER_NAME : 0;
    }
    for (i = 0; i < E.numrows && ok; ++i) {
        erow *row = &E.row[i];
        ok = fwrite(row->chars, 1, row->size, fp) == (unsigned)row->size;
        if (ok && row->eol)
            ok = fwrite(ending(row->eol), 1, row->eol, fp) == row->eol;
        bytes += (long)row->size + row->eol;
    }
    /* Legacy readers need a text terminator in the final physical record. */
    if (E.eofmark || !fs_exact()) {
        if (putc(26, fp) == EOF)
            ok = 0;
        ++bytes;
    }
    if (ferror(fp))
        ok = 0;
    if (fclose(fp))
        ok = 0;
    if (!ok || !fs_setlength(temporary, bytes)) {
        unlink(temporary);
        strcpy(E.message, "Save failed writing temporary file.");
        return 0;
    }
    status = fs_stamp(temporary, &written)
                 ? fs_replace(temporary, E.filename, expected, &E.observed)
                 : 0;
    /* Recovery diagnostics can write directly to the console during rename. */
    screenInvalidate();
    if (status == FS_CHANGED) {
        E.confirm_save = 1;
        sprintf(E.message, "Disk file changed. Copy: %s.", leaf(temporary));
        return 0;
    }
    if (!status) {
        sprintf(E.message, "Save failed. Edited copy: %s", leaf(temporary));
        return 0;
    }
    E.saved = written;
    E.needs_crlf = E.dirty = 0;
    strcpy(E.message, "Saved.");
    return 1;
}
