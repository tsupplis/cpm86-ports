/* Each command starts a topic. Indented lines belong to the preceding
 * command. Both consoles use this reference and the same topic lookup. */
#include <string.h>
#include "screen.h"

static const char *reference[] = {
    "CREATE table",
    "  Define fields such as NAME C 30, PRICE N 9 2, DUE D or PAID L.",
    "  Enter accepts a field. Up/Down selects it. Ctrl-D removes it.",
    "  Ctrl-W creates the table. Esc discards the definition.",
    "USE table",
    "  Open one DBF for exclusive editing. The .DBF extension is optional.",
    "CLOSE",
    "  Flush the index and close the current table.",
    "BROWSE",
    "  Arrows select a row and column. Enter edits. Esc returns.",
    "  PgUp/PgDn change pages. Home/End jump to the first or last row.",
    "EDIT",
    "  Up/Down select fields. Ctrl-U clears a value. Ctrl-W saves the row.",
    "  Dates use YYYYMMDD. Logical fields accept T/F, Y/N or ?.",
    "  Esc discards all unsaved changes to this record.",
    "APPEND [BLANK]",
    "  Ctrl-W saves and starts another record. Esc discards the current draft.",
    "  APPEND BLANK writes one empty record immediately.",
    "REPLACE field WITH value",
    "  Quote text containing spaces. Use two empty quotes to clear a field.",
    "DELETE",
    "  Mark the current record. Marked rows remain visible with a star.",
    "RECALL",
    "  Remove the deletion mark from the current record.",
    "DISPLAY [STRUCTURE]",
    "  Show this record or list the field definitions.",
    "LIST [FOR field = value]",
    "  List matching rows without moving the current record.",
    "GO TOP | GO BOTTOM | GO n",
    "  TOP and BOTTOM follow the selected order. A number is physical.",
    "SKIP [n]",
    "  Move forward or backward in the selected order. Default is one.",
    "LOCATE FOR field = value",
    "  Find the first matching record. Character matching is case sensitive.",
    "CONTINUE",
    "  Find the next match for the last LOCATE.",
    "INDEX ON field TO file",
    "  Build an NDX on a character (up to 100 bytes), number or date field.",
    "SET INDEX TO [file]",
    "  Attach an existing index. Omit the file to detach it.",
    "SET ORDER TO INDEX | SET ORDER TO NATURAL",
    "  Choose index or physical order for navigation and listing.",
    "SEEK value",
    "  Find an exact key in the attached index.",
    "HELP [command]",
    "  For example, HELP CREATE opens the field designer instructions.",
    "QUIT",
    "  Close the table and return to CP/M."
};

int screen_help(const char *topic)
{
    int i, count = sizeof(reference) / sizeof(reference[0]);
    char name[16];
    input_t in;
    for (i = 0; i < count; ++i) {
        if (reference[i][0] == ' ') continue;
        strncpy(name, reference[i], sizeof(name)-1);
        name[sizeof(name)-1] = 0;
        begin_line(&in, name);
        if (!topic || equal_word(topic, word(&in))) {
            screen_reference(reference, count, i);
            return 1;
        }
    }
    return 0;
}
