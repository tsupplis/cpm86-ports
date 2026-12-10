#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "sweep.h"

/* Area prompts also accept the predecessor's abbreviated B or B3. */
static int location(char *input, Area base, Area *area, char *mask)
{
    int n = strlen(input), i = 1;
    if (n && input[0] >= 'A' && input[0] <= 'P') {
        while (isdigit(input[i]))
            ++i;
        if (i == n && n <= 3)
            strcpy(input + n, ":");
    }
    return parse_spec(input, base, area, mask);
}

static void change_directory(Browser *b)
{
    char input[32], mask[NAME_LEN];
    Area area;
    if (!console_line("Drive/user or mask: ", input, sizeof(input)))
        return;
    if (!location(input, b->area, &area, mask))
        puts("Use B:, B3: or B3:*.TXT");
    else if (!browse_open(b, area, mask))
        puts("Cannot load directory");
}

static int confirm_copy(const char *target)
{
    char prompt[48];
    sprintf(prompt, "Replace %s?", target);
    return console_yes(prompt);
}

static void copy_message(const char *target, int status, const CopyReport *report)
{
    if (status == COPY_OK)
        printf("Verified %s (%ld bytes)\n", target, report->size);
    else {
        const char *reason;
        switch (status) {
        case COPY_DECLINED:
            reason = "Skipped";
            break;
        case COPY_PROTECTED:
            reason = "Read-only destination";
            break;
        case COPY_INSPECT:
            reason = "Cannot inspect destination";
            break;
        case COPY_SOURCE:
            reason = "Cannot read source";
            break;
        case COPY_CREATE:
            reason = "Cannot create temporary file";
            break;
        case COPY_VERIFY:
            reason = "Copy or verification failed";
            break;
        case COPY_CHANGED:
            reason = "Source changed or became unreadable";
            break;
        case COPY_FLAGS:
            reason = "Check file attributes at destination";
            break;
        case COPY_UNSUPPORTED:
            reason = "Destination cannot preserve source attributes";
            break;
        default:
            reason = "Destination changed or unavailable";
            break;
        }
        printf("%s: %s\n", reason, target);
    }
    if (report->temporary[0])
        printf("Copy retained at %s\n", report->temporary);
    if (report->backup[0])
        printf("Check backup at %s\n", report->backup);
}

/* A batch walks the entire snapshot: tags survive hiding a system file.
 * Confirmation and recovery are per file, so a failed copy does not
 * prevent the rest of the selection from being tried. */
static void copy_selection(Browser *b, int batch)
{
    char input[32], mask[NAME_LEN], src[PATH_LEN], dst[PATH_LEN];
    CopyReport report;
    int i, status, selected = 0, copied = 0, skipped = 0;
    Area area;
    if (!console_line("Copy to drive/user: ", input, sizeof(input)))
        return;
    if (!location(input, b->area, &area, mask) || strcmp(mask, "*.*") || !strchr(input, ':') ||
        strchr(input, ':')[1]) {
        puts("Use a drive and optional user, e.g. B3:");
        return;
    }
    if (disk_same_area(area, b->area)) {
        puts("Choose a different drive or user");
        return;
    }
    for (i = 0; i < b->count; ++i) {
        Entry *e = &b->entries[i];
        if (batch ? !e->tagged : i != b->current)
            continue;
        ++selected;
        disk_path(src, b->area, e->name);
        disk_path(dst, area, e->name);
        status = copy_file(src, dst, confirm_copy, &report);
        copy_message(dst, status, &report);
        if (status == COPY_DECLINED)
            ++skipped;
        if (status == COPY_OK)
            ++copied;
    }
    if (batch)
        printf("%d of %d tagged files copied, %d skipped, %d failed\n", copied, selected, skipped,
               selected - copied - skipped);
}

static void tag(Browser *b, int on)
{
    unsigned long kb = 0;
    int i, n = 0;
    b->entries[b->current].tagged = on;
    for (i = 0; i < b->count; ++i)
        if (b->entries[i].tagged) {
            kb += b->entries[i].allocated;
            ++n;
        }
    printf("%d tagged (%lu KiB allocated)\n", n, kb);
    browse_step(b, 1, 1);
}

static void file_command(Browser *b, int key)
{
    char input[32], path[PATH_LEN], prompt[48];
    Entry *e = &b->entries[b->current];
    long size;
    disk_path(path, b->area, e->name);
    switch (key) {
    case 'T':
    case 'U':
        tag(b, key == 'T');
        break;
    case 'G':
        if (console_line("Go to mask: ", input, sizeof(input)) &&
            (!valid_name(input, 1) || !browse_find(b, input)))
            puts("No match");
        break;
    case 'L':
        size = disk_length(path);
        if (size < 0)
            puts("Length unavailable");
        else
            printf("%ld bytes, %lu KiB allocated\n", size, e->allocated);
        break;
    case 'C':
        copy_selection(b, 0);
        break;
    case 'V':
    case 'P':
    case 'Y':
        text_output(path, key);
        break;
    case 'R':
        if (e->readonly)
            puts("Read-only file");
        else if (console_line("New filename: ", input, sizeof(input))) {
            if (!valid_name(input, 0))
                puts("Use a literal 8.3 filename");
            else {
                int status = disk_rename(b->area, e->name, input);
                if (status == RENAME_FAILED)
                    puts("Rename failed");
                else {
                    browse_renamed(b, input);
                    if (status == RENAME_ATTRS) {
                        /* The new name is real even on partial success. Reload
                         * the flags used for filtering and write protection. */
                        printf("Renamed to %s. Check file attributes.\n", input);
                        strcpy(input, b->pattern);
                        if (browse_open(b, b->area, input))
                            puts("Directory reloaded. Tags cleared.");
                        else
                            puts("Cannot refresh directory. Use N to reload.");
                    }
                }
            }
        }
        break;
    case 'D':
    case 4:
        sprintf(prompt, "Delete %s?", path);
        if (e->readonly)
            puts("Read-only file");
        else if (console_yes(prompt)) {
            if (disk_delete(b->area, e->name))
                browse_remove(b);
            else
                puts("Delete failed");
        }
        break;
    default:
        puts("Press ? for commands");
    }
}

int main(int argc, char **argv)
{
    Browser browser;
    Area area;
    char pattern[NAME_LEN];
    int files_on_line = 0;
    int key;
    long space;
    disk_init();
    memset(&browser, 0, sizeof(browser));
    if (argc > 2 || !parse_spec(argc == 2 ? argv[1] : "", disk_current(), &area, pattern)) {
        puts("Usage: SWEEP [B3:][*.TXT]");
        return 1;
    }
    if (!browse_open(&browser, area, pattern)) {
        puts("Cannot load directory");
        return 1;
    }
    display_help();
    for (;;) {
        files_on_line = display_prompt(&browser, files_on_line);
        /* An empty listing stays at the same prompt. Only
         * commands that address the area or the saved tags need a new line. */
        do {
            key = toupper(console_key());
        } while (browser.current < 0 && !strchr("?HNMOSX\033", key));
        /* Overwrite the consumed prompt; the space restores the original
         * cursor column so the next file still starts in its fixed slot. */
        fputs("\b ", stdout);
        if (key == ' ' || key == '\r' || key == '\n' || key == 'B' || key == 8 || key == 'J') {
            browse_step(&browser, key == 'B' || key == 8 ? -1 : 1, key == 'J' ? 22 : 1);
            continue;
        }
        putchar('\n');
        files_on_line = 0;
        if (key == 'X' || key == 27)
            break;
        switch (key) {
        case '?':
        case 'H':
            putchar('\n');
            display_help();
            break;
        case 'M':
            copy_selection(&browser, 1);
            break;
        case 'N':
            change_directory(&browser);
            break;
        case 'O':
            browse_filter(&browser);
            break;
        case 'S':
            space = disk_free_k(browser.area);
            if (space < 0)
                puts("Free space unavailable");
            else
                printf("%ld KiB free on %c:\n", space, 'A' + browser.area.drive);
            break;
        default:
            file_command(&browser, key);
        }
    }
    free(browser.entries);
    return 0;
}
