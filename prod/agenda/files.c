/* Native records carry an ISO date, type and fixed-width detail field.
 * END detects truncation even on a record boundary. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "files.h"
#include "fsave.h"

#define SIGNATURE "AGENDA 1"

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
        if (n == TEXT_LEN + 19 || c < 32 || c > 126)
            return -1;
        line[n++] = c;
    }
}

/* The detail field is HH:MM, ----- for a note, or priority and
 * completion followed by three dashes. Validate before publication. */
static int read_book(FILE *file, book_t *pending)
{
    char line[TEXT_LEN + 20];
    entry_t item;
    if (record(file, line) != 1 || strcmp(line, SIGNATURE))
        return 0;
    while (record(file, line) == 1) {
        if (!strcmp(line, "END"))
            return record(file, line) == 0;
        if (strlen(line) < 20 || line[10] != ' ' || line[12] != ' ' || line[18] != ' ')
            return 0;
        line[10] = line[18] = 0;
        memset(&item, 0, sizeof(item));
        if (!parse_date(line, &item.date))
            return 0;
        item.kind = line[11];
        if (item.kind == APPT)
            strcpy(item.time, line + 13);
        else if (item.kind == TASK) {
            if (strcmp(line + 15, "---"))
                return 0;
            item.priority = line[13];
            item.done = line[14] - '0';
        } else if (item.kind != NOTE || strcmp(line + 13, "-----"))
            return 0;
        strcpy(item.text, line + 19);
        if (insert_entry(pending, &item) < 0)
            return 0;
    }
    return 0;
}

/* Stage the load on the heap. A bad file must leave the live agenda,
 * its disk stamp and the caller's independent undo snapshot intact. */
const char *open_book(book_t *book, const char *name)
{
    FILE *file;
    book_t *pending;
    file_stamp loaded;
    const char *error = NULL;

    if (!valid_name(name, "AGD"))
        return "Use an 8.3 name ending in .AGD";
    file = fopen(name, "r");
    if (!file)
        return "Cannot open agenda";
    pending = calloc(1, sizeof(book_t));
    loaded.size = 0;
    loaded.crc = ~0UL;
    if (!pending)
        error = "Insufficient memory to open agenda";
    else if (!fs_count_rest(&loaded, file) || fseek(file, 0L, SEEK_SET) != 0)
        error = "Cannot verify agenda";
    else if (!read_book(file, pending))
        error = "Invalid, incomplete or oversized agenda";
    if (fclose(file) != 0)
        error = "Cannot finish reading agenda";
    if (!error) {
        memcpy(book, pending, sizeof(book_t));
        strcpy(active, name);
        baseline = loaded;
    }
    free(pending);
    return error;
}

/* Export the complete selected day even when the list is scrolled.
 * Screen and printer share the same ordering and field formatting. */
static int write_book_data(FILE *file, const book_t *book, const date_t *day)
{
    char line[TEXT_LEN + 9], stamp[11];
    int i, count = 0;
    const entry_t *e;
    if (day) {
        day_title(line, day);
        fprintf(file, "%s\n\n", line);
    } else
        fputs(SIGNATURE "\n", file);
    for (i = 0; i < book->count; ++i) {
        e = &book->items[i];
        if (day) {
            if (compare_date(day, &e->date))
                continue;
            entry_text(line, e);
            fprintf(file, "%s\n", line);
            ++count;
        } else {
            date_text(stamp, &e->date);
            fprintf(file, "%s %c ", stamp, e->kind);
            if (e->kind == TASK)
                fprintf(file, "%c%d---", e->priority, e->done);
            else
                fputs(e->kind == NOTE ? "-----" : e->time, file);
            fprintf(file, " %s\n", e->text);
        }
        if (ferror(file))
            return 0;
    }
    if (!day)
        fputs("END\n", file);
    else if (!count)
        fputs("No entries.\n", file);
    return !ferror(file);
}

const char *write_book(const book_t *book, const char *name, const date_t *day,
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

    if (!valid_name(name, day ? "TXT" : "AGD"))
        return day ? "Use an 8.3 name ending in .TXT" : "Use an 8.3 name ending in .AGD";

    /* Save As and Export create new files. Only an unchanged working
     * file may be replaced. Check the actual version at commit time. */
    absent.size = -1;
    if (!current && active[0] && fs_same(name, active))
        return "File already exists - choose another name";
    expected = current ? &baseline : &absent;
    file = fs_create(tmp, sizeof(tmp), name);
    if (!file)
        return "Cannot create temporary file";
    ok = write_book_data(file, book, day);
    if (fclose(file) != 0 || !ok || (!day && !fs_stamp(tmp, &written))) {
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
    if (!day) {
        if (!current)
            strcpy(active, name);
        baseline = written;
    }
    return NULL;
}
