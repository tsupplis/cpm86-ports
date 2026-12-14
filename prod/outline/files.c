/* Each native record contains a kind, one ASCII depth digit, a space
 * and the unescaped entry. END distinguishes a complete file from a
 * truncated prefix that happens to end on a record boundary. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "files.h"
#include "fsave.h"

#define SIGNATURE "OUTLINE 1"

static char active[NAME_LEN + 1];
static file_stamp baseline;

const char *active_name(void)
{
    return active;
}

static int valid_name(const char *name, const char *extension)
{
    const char *p;
    if (strlen(name) > NAME_LEN || !fs_valid_name(name))
        return 0;
    p = strchr(name, '.');
    if (!p)
        return 0;
    while (*extension)
        if (toupper(*++p) != *extension++)
            return 0;
    return !p[1];
}

/* Accept CRLF and LF. A record must be complete, printable and bounded.
 * Distinguish a logical Ctrl-Z from a malformed record or an I/O fault. */
static int record(FILE *file, char *line)
{
    int c, n = 0;
    for (;;) {
        c = fgetc(file);
        /* CP/M can expose the remainder of the last 128-byte record
         * as zeroes. Only an all-zero suffix is padding. */
        if (!c && !n) {
            do {
                c = fgetc(file);
            } while (!c);
            return c == EOF && !ferror(file) ? 0 : -1;
        }
        if (c == EOF || c == 26)
            return n || ferror(file) ? -1 : 0;
        if (c == '\r') {
            c = fgetc(file);
            if (c != '\n')
                return -1;
        }
        if (c == '\n') {
            line[n] = 0;
            return 1;
        }
        if (n == TEXT_LEN + 3 || c < 32 || c > 126)
            return -1;
        line[n++] = c;
    }
}

static int read_tree(FILE *file, Tree *pending)
{
    char line[TEXT_LEN + 4];
    if (record(file, line) != 1 || strcmp(line, SIGNATURE))
        return 0;
    while (record(file, line) == 1) {
        if (!strcmp(line, "END"))
            return record(file, line) == 0;
        if (strlen(line) < 4 || line[2] != ' ' ||
            !append_item(pending, line[1] - '0', line[0], line + 3))
            return 0;
    }
    return 0;
}

/* Stage the load on the heap. A bad file must leave the live outline,
 * its disk stamp and the caller's independent undo snapshot intact. */
const char *open_outline(Tree *tree, const char *name)
{
    FILE *file;
    Tree *pending;
    file_stamp loaded;
    const char *error = NULL;

    if (!valid_name(name, "OTL"))
        return "Use an 8.3 name ending in .OTL";
    file = fopen(name, "r");
    if (!file)
        return "Cannot open outline";
    pending = calloc(1, sizeof(Tree));
    loaded.size = 0;
    loaded.crc = ~0UL;
    if (!pending)
        error = "Insufficient memory to open outline";
    else if (!fs_count_rest(&loaded, file) || fseek(file, 0L, SEEK_SET) != 0)
        error = "Cannot verify outline";
    else if (!read_tree(file, pending))
        error = "Invalid, incomplete or oversized outline";
    if (fclose(file) != 0)
        error = "Cannot finish reading outline";
    if (!error) {
        memcpy(tree, pending, sizeof(Tree));
        strcpy(active, name);
        baseline = loaded;
    }
    free(pending);
    return error;
}

/* Both formats traverse physical records, never the filtered screen.
 * Aztec text output translates newline to CRLF for CP/M editors. */
static int write_tree(FILE *file, const Tree *tree, int plain)
{
    const Item *item;
    int i, depth;
    if (!plain)
        fputs(SIGNATURE "\n", file);
    for (i = 0; i < tree->count; ++i) {
        item = &tree->items[i];
        if (plain) {
            for (depth = 0; depth < item->depth; ++depth)
                fputs("  ", file);
            if (item->kind == NOTE)
                fputs("- ", file);
        } else {
            fputc(item->kind, file);
            fputc('0' + item->depth, file);
            fputc(' ', file);
        }
        fputs(item->text, file);
        fputs("\n", file);
        if (ferror(file))
            return 0;
    }
    if (!plain)
        fputs("END\n", file);
    return !ferror(file);
}

const char *write_outline(const Tree *tree, const char *name, int plain,
                          const char **warning)
{
    static char message[80];
    char tmp[FS_NAME], backup[FS_NAME];
    FILE *file;
    file_stamp written, absent;
    const file_stamp *expected;
    int current = !name;
    int ok;

    *warning = NULL;
    if (current)
        name = active;

    if (!valid_name(name, plain ? "TXT" : "OTL"))
        return plain ? "Use an 8.3 name ending in .TXT" : "Use an 8.3 name ending in .OTL";

    /* Save As and Export create new files. Only an unchanged working
     * file may be replaced. Check the actual version at commit time. */
    absent.size = -1;
    if (!current && active[0] && fs_same(name, active))
        return "File already exists - choose another name";
    expected = current ? &baseline : &absent;
    file = fs_create(tmp, sizeof(tmp), name);
    if (!file)
        return "Cannot create temporary file";
    ok = write_tree(file, tree, plain);
    if (fclose(file) != 0 || !ok || (!plain && !fs_stamp(tmp, &written))) {
        remove(tmp);
        return "Write failed - check disk space";
    }
    ok = fs_commit(tmp, name, expected, backup);
    if (ok == FS_CHANGED) {
        remove(tmp);
        return current ? "File changed on disk - use W to save a copy"
                       : "File already exists - choose another name";
    }
    /* Temporary names use the validated drive/user prefix and FSxxxx.TMP.
     * Even with both recovery paths the message fits one console row. */
    if (!ok) {
        if (*backup)
            sprintf(message, "Save failed - original %s, edits %s", backup, tmp);
        else
            sprintf(message, "Save failed - edited copy in %s", tmp);
        return message;
    }
    if (*backup) {
        sprintf(message, "Saved - previous version in %s", backup);
        *warning = message;
    }
    if (!plain) {
        if (!current)
            strcpy(active, name);
        baseline = written;
    }
    return NULL;
}
