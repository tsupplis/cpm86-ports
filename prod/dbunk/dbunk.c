/* The interactive shell owns its table and both line prompts.
 * Parse an entire command before asking the table module to change a row. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "screen.h"
#include "syntax.h"
#include "field.h"
#include "table.h"

#define LINE_SIZE 256
#define BAD_SYNTAX (-15)
#define NEED_TABLE (-16)
#define TABLE_BUSY (-17)

static int read_line(const char *prompt, char *line)
{
    return screen_read(prompt, line, LINE_SIZE);
}

static void report(int rc)
{
    const char *why;
    switch (rc) {
    case DBF_OK: return;
    case DBF_IO: why = "File I/O error (check name, access and disk space)"; break;
    case DBF_FORMAT: why = "Invalid DBF layout"; break;
    case DBF_TYPE: why = "Unsupported DBF type"; break;
    case DBF_RANGE: why = "DBF limit exceeded"; break;
    case DBF_MEMORY: why = "Out of memory"; break;
    case DBF_RDONLY: why = "Table is read-only"; break;
    case NO_RECORD: why = "Record out of range"; break;
    case NDX_INVALID: why = "Invalid or stale NDX"; break;
    case NDX_UNSUPPORTED: why = "Expected matching C (1-100 bytes), N or D field"; break;
    case NDX_UNFINISHED: why = "Incomplete index; rebuild with INDEX ON"; break;
    case NDX_ABSENT: why = "Set an index first"; break;
    case NDX_MISS:
    case NOT_FOUND: why = "No match"; break;
    case NO_SEARCH: why = "Use LOCATE first"; break;
    case BAD_FIELD: why = "Unknown field"; break;
    case BAD_VALUE: why = "Invalid field value or width"; break;
    case NEED_TABLE: why = "Open a table first"; break;
    case TABLE_BUSY: why = "Close the current table first"; break;
    default: why = "Syntax error";
    }
    screen_text("? ");
    screen_line(why);
}

/* Refuse ambiguous filenames (including wildcards and truncated 8.3
 * names) before passing them to the CP/M runtime. */
static int file_path(const char *s, char *path, const char *suffix)
{
    int base = 0, ext = 0, dot = 0;
    char c, *out = path;
    if (!s || !*s) return 0;
    if (s[1] == ':') {
        c = *s++;
        if (c >= 'a' && c <= 'p') c -= 'a' - 'A';
        if (c < 'A' || c > 'P') return 0;
        *out++ = c; *out++ = *s++;
    }
    while ((c = *s++) != 0) {
        if (c == '.') {
            if (dot || !base) return 0;
            dot = 1;
        } else {
            if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
            if (!(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9') &&
                c != '_' && c != '-') return 0;
            if (dot) { if (++ext > 3) return 0; }
            else if (++base > 8) return 0;
        }
        *out++ = c;
    }
    if (!base || (dot && !ext)) return 0;
    strcpy(out, dot ? "" : suffix);
    return 1;
}

static int create_table(table_t *t, const char *path, int *done)
{
    int action, rc = DBF_OK;
    schema_t *s = calloc(1, sizeof(*s));
    if (!s) return DBF_MEMORY;
    s->width = 1;
    action = screen_create(path, s);
    if (action < 0) *done = 1;
    if (action > 0)
        rc = s->count ? dbf_create(&t->db, path, s->fields, s->count) : BAD_SYNTAX;
    free(s);
    return rc;
}

static void structure(dbf_t *db)
{
    int i;
    const dbf_field_t *f;
    char text[64];
    sprintf(text, "%ld records", dbf_count(db));
    screen_line(text);
    for (i = 0; i < dbf_fields(db); ++i) {
        f = dbf_field(db, i);
        sprintf(text, "%s %c %d %d", f->name, f->type, (int)f->width, (int)f->decimals);
        screen_line(text);
    }
}

static int show_row(dbf_t *db, long pos)
{
    int i, n, rc;
    char value[256];
    char number[16];
    sprintf(number, "#%ld%s", pos + 1, dbf_deleted(db) ? "*" : "");
    screen_text(number);
    for (i = 0; i < dbf_fields(db); ++i) {
        rc = field_read(db, i, value, sizeof(value));
        if (rc) return rc;
        n = strlen(value);
        while (n && value[n-1] == ' ') value[--n] = 0;
        screen_text(" ");
        screen_text(dbf_field(db, i)->name);
        screen_text("=");
        screen_text(value);
    }
    screen_line("");
    return DBF_OK;
}

/* Split at the first equals sign: later signs belong to the value. */
static int condition(table_t *t, input_t *in, filter_t *f)
{
    input_t rhs;
    char *equals, *name, *value;
    if (!equal_word(word(in), "FOR")) return BAD_SYNTAX;
    equals = strchr(in->next, '=');
    if (!equals) return BAD_SYNTAX;
    *equals = 0;
    begin_line(&rhs, equals + 1);
    name = word(in);
    value = word(&rhs);
    if (!name || !value || !end_of_line(in) || !end_of_line(&rhs)) return BAD_SYNTAX;
    return table_filter(t, name, value, f);
}

/* Index files have a fixed extension, even when supplied explicitly. */
static int index_path(const char *arg, char *path)
{
    return file_path(arg, path, ".NDX") && !strcmp(strchr(path, '.'), ".NDX");
}

static int index_command(table_t *t, input_t *in, int create)
{
    char *arg, *name = NULL, path[16];
    arg = word(in);
    if (!create && equal_word(arg, "ORDER")) {
        if (!equal_word(word(in), "TO")) return BAD_SYNTAX;
        arg = word(in);
        if (!end_of_line(in)) return BAD_SYNTAX;
        if (equal_word(arg, "INDEX")) return table_order(t, 1);
        if (equal_word(arg, "NATURAL")) return table_order(t, 0);
        return BAD_SYNTAX;
    }
    if (!equal_word(arg, create ? "ON" : "INDEX")) return BAD_SYNTAX;
    if (create) name = word(in);
    if (!equal_word(word(in), "TO")) return BAD_SYNTAX;
    arg = word(in);
    if (!end_of_line(in)) return BAD_SYNTAX;
    if (!create && !arg) return table_index(t, NULL, NULL);
    if (!index_path(arg, path)) return BAD_SYNTAX;
    return table_index(t, name, path);
}

static int execute(table_t *t, char *line, int *done)
{
    input_t in;
    char *cmd, *arg, *val, path[16];
    filter_t filter;
    long n;
    int rc;
    begin_line(&in, line);
    cmd = word(&in);
    if (!cmd) return in.bad ? BAD_SYNTAX : DBF_OK;
    if (equal_word(cmd, "HELP")) {
        arg = word(&in);
        return end_of_line(&in) && screen_help(arg) ? DBF_OK : BAD_SYNTAX;
    }
    if (equal_word(cmd, "QUIT") && end_of_line(&in)) { *done = 1; return DBF_OK; }
    if (equal_word(cmd, "CLOSE") && end_of_line(&in)) return table_close(t);
    if (equal_word(cmd, "USE") || equal_word(cmd, "CREATE")) {
        arg = word(&in);
        if (!file_path(arg, path, ".DBF") || !end_of_line(&in)) return BAD_SYNTAX;
        if (t->db) return TABLE_BUSY;
        if (equal_word(cmd, "CREATE")) rc = create_table(t, path, done);
        else rc = table_open(t, path);
        if (!rc && t->db) strcpy(t->name, path);
        return rc;
    }
    if (!t->db) return NEED_TABLE;
    if (equal_word(cmd, "EDIT") && end_of_line(&in)) return screen_edit(t, 0);
    if (equal_word(cmd, "BROWSE") && end_of_line(&in)) return screen_browse(t);
    if (equal_word(cmd, "INDEX")) return index_command(t, &in, 1);
    if (equal_word(cmd, "SET")) return index_command(t, &in, 0);
    if (equal_word(cmd, "SEEK")) {
        val = word(&in);
        if (!val || !end_of_line(&in)) return BAD_SYNTAX;
        return table_seek(t, val, show_row);
    }
    if (equal_word(cmd, "DISPLAY")) {
        if (end_of_line(&in)) return table_show(t, show_row);
        if (!equal_word(word(&in), "STRUCTURE") || !end_of_line(&in)) return BAD_SYNTAX;
        structure(t->db);
        return DBF_OK;
    }
    if (equal_word(cmd, "LIST") || equal_word(cmd, "LOCATE")) {
        if (equal_word(cmd, "LIST") && end_of_line(&in)) return table_list(t, NULL, show_row);
        rc = condition(t, &in, &filter);
        if (rc) return rc;
        if (equal_word(cmd, "LIST")) return table_list(t, &filter, show_row);
        return table_locate(t, &filter, show_row);
    }
    if (equal_word(cmd, "CONTINUE") && end_of_line(&in))
        return table_locate(t, NULL, show_row);
    if (equal_word(cmd, "GO")) {
        arg = word(&in);
        if (!arg || !end_of_line(&in)) return BAD_SYNTAX;
        if (equal_word(arg, "TOP")) return table_edge(t, 0);
        if (equal_word(arg, "BOTTOM")) return table_edge(t, 1);
        if (!integer(arg, &n) || n < 1) return NO_RECORD;
        return table_go(t, n - 1);
    }
    if (equal_word(cmd, "SKIP")) {
        n = 1;
        arg = word(&in);
        if ((arg && !integer(arg, &n)) || !end_of_line(&in)) return BAD_SYNTAX;
        return table_skip(t, n);
    }
    if (equal_word(cmd, "APPEND") && end_of_line(&in)) return screen_append(t);
    if (equal_word(cmd, "APPEND") && equal_word(word(&in), "BLANK") && end_of_line(&in))
        return table_append(t);
    if (equal_word(cmd, "REPLACE")) {
        arg = word(&in);
        if (!arg || !equal_word(word(&in), "WITH")) return BAD_SYNTAX;
        val = word(&in);
        if (!val || !end_of_line(&in)) return BAD_SYNTAX;
        rc = table_filter(t, arg, val, &filter);
        return rc ? rc : table_replace(t, &filter);
    }
    if (equal_word(cmd, "DELETE") && end_of_line(&in)) return table_mark(t, 1);
    if (equal_word(cmd, "RECALL") && end_of_line(&in)) return table_mark(t, 0);
    return BAD_SYNTAX;
}

int main(void)
{
    static table_t table;
    static char line[LINE_SIZE];
    int done = 0, rc;
    if (!screen_open()) return 1;
    screen_line("DBUNK   HELP lists commands.");
    while (!done && read_line(". ", line))
        report(execute(&table, line, &done));
    rc = table_close(&table);
    report(rc);
    screen_close();
    return rc != DBF_OK;
}
