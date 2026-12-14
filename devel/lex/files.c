/* CP/M text input and publication of LEXYY.C. The current drive owns
 * the output, even when the specification is on another disk. */
#include <fcntl.h>
#include <unistd.h>
#include "ldefs.h"

#define OUTPUT "LEXYY.C"
#define TEMP   "LEXYY.TMP"
#define BACKUP "LEXYY.BAK"

static int temporary;

/* Accept one drive-qualified 8.3 name. Never let the FCB routines
 * silently truncate a component or interpret a wildcard. */
void open_spec(const char *arg)
{
    static char path[16];
    char *p = path;
    int n = 0, ext = 0, c;

    if (arg[0] && arg[1] == ':') {
        c = toupper((unsigned char)*arg);
        if (c < 'A' || c > 'P') error("Invalid drive");
        *p++ = c;
        *p++ = ':';
        arg += 2;
    }
    while (*arg) {
        c = (unsigned char)*arg++;
        c = toupper(c);
        if (c == '.' && !ext && n) {
            ext = 1;
            n = 0;
        } else if ((!isalnum(c) && c != '_' && c != '-') || ++n > (ext ? 3 : 8))
            error("Expected [drive:]name[.ext] in CP/M 8.3 format");
        *p++ = c;
    }
    if (!n) error("Missing filename or extension");
    strcpy(p, ext ? "" : ".L");
    p = path[1] == ':' ? path + 2 : path;
    if (!strcmp(p, OUTPUT) || !strcmp(p, TEMP) || !strcmp(p, BACKUP))
        error("Reserved output name");
    yyfile = path;
    fin = fopen(path, "r");
    if (!fin) error("Cannot open input");
}

/* Do not read past a logical EOF into the last 128-byte record. */
int spec_char(void)
{
    int c;
    do c = getc(fin); while (c == '\r');
    if (c == EOF && ferror(fin)) error("Cannot read input");
    return c == 26 || !c ? EOF : c;
}

void start_output(void)
{
    int fd;
    if (fout == stdout) return;
    fd = open(TEMP, O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (fd < 0) error("Cannot create " TEMP);
    temporary = 1;
    fout = fdopen(fd, "w");
    if (!fout) {
        close(fd);
        error("Cannot open " TEMP);
    }
}

void discard_output(void)
{
    if (!temporary) return;
    if (fout) fclose(fout);
    unlink(TEMP);
}

/* Aztec rename can replace an existing destination. Refuse an occupied
 * backup name, and keep the original recoverable if publication fails. */
void finish_output(void)
{
    int failed, old, fd;
    if (!temporary) return;
    failed = ferror(fout);
    if (fclose(fout)) failed = 1;
    fout = NULL;
    if (failed) error("Cannot write " TEMP);
    fd = open(BACKUP, O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (fd < 0) error("Cannot reserve " BACKUP);
    if (close(fd) || unlink(BACKUP)) error("Cannot release " BACKUP);
    fd = open(OUTPUT, O_RDONLY);
    old = fd >= 0;
    if (old && (close(fd) || rename(OUTPUT, BACKUP)))
        error("Cannot back up " OUTPUT);
    if (rename(TEMP, OUTPUT)) {
        if (old && rename(BACKUP, OUTPUT)) error("Recover original from " BACKUP);
        error("Cannot install " OUTPUT);
    }
    temporary = 0;
    if (old && unlink(BACKUP)) warning("Previous output retained in " BACKUP);
}
