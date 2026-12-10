#ifndef SWEEP_H
#define SWEEP_H

#include "names.h"
#include "copy.h"

typedef struct {
    char name[NAME_LEN];
    unsigned char system, hidden, readonly, tagged;
    unsigned long allocated;
} Entry;

/* Browser owns the sorted entries. current is -1 when the active
 * visibility filter has no matches. Tags belong to this directory snapshot. */
typedef struct {
    Entry *entries;
    int count, current, all;
    Area area;
    char pattern[NAME_LEN];
} Browser;

int browse_open(Browser *b, Area area, const char *pattern);
void browse_step(Browser *b, int direction, int steps);
int browse_find(Browser *b, const char *pattern);
void browse_filter(Browser *b);
void browse_remove(Browser *b);
void browse_renamed(Browser *b, const char *name);

void disk_init(void);
Area disk_current(void);
/* On success the caller owns *entries, including an empty (NULL) list.
 * On failure neither output changes, so browse_open can retain its snapshot. */
int disk_scan(Area area, const char *pattern, Entry **entries, int *count);
void disk_path(char *path, Area area, const char *name);
long disk_length(const char *path);
long disk_free_k(Area area);
/* A metadata error means the new name exists and the snapshot must follow it. */
enum RenameStatus { RENAME_FAILED, RENAME_OK, RENAME_ATTRS };
int disk_rename(Area area, const char *from, const char *to);
int disk_delete(Area area, const char *name);
int disk_same_area(Area a, Area b);

/* Counts the files and characters already printed on this console line.
 * Set files to zero after a command starts a fresh line. */
typedef struct {
    int files, width;
} PromptRow;
void display_prompt(const Browser *b, PromptRow *row);
void display_help(void);

int console_key(void);
int console_line(const char *prompt, char *out, int capacity);
int console_yes(const char *prompt);
void text_output(const char *path, int command);

#endif
