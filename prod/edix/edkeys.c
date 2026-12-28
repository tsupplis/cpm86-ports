/* EDIX bindings shared by the CP/M console and the DOS BIOS console. */
#include "edkeys.h"

/* Concurrent XIOS encodes keypad and function keys as scan | 0x80.
 * BIOS reports the same scans in AH for extended keys. Both keyboards
 * distinguish keypad Delete from the Backspace character (08h). */
int editorScanKey(int scan)
{
    switch (scan) {
    case 0x3b: return HELP_KEY;
    case 0x73: return WORD_LEFT;
    case 0x74: return WORD_RIGHT;
    case 0x52: return INSERT_KEY;
    case 0x47: return HOME_KEY;
    case 0x48: return ARROW_UP;
    case 0x49: return PAGE_UP;
    case 0x4b: return ARROW_LEFT;
    case 0x4d: return ARROW_RIGHT;
    case 0x4f: return END_KEY;
    case 0x50: return ARROW_DOWN;
    case 0x51: return PAGE_DOWN;
    case 0x53: return DEL_KEY;
    }
    return 0;
}

int editorReadKey(void)
{
    int c = screenReadKey();
    switch (c) {
    /* Ctrl-L also works when an expanded console cannot send F1. */
    case CTRL_KEY('L'):
        return HELP_KEY;
    case CTRL_KEY('B'):
        return MARK_KEY;
    case CTRL_KEY('Z'):
        return UNDO_KEY;
    case 10:
        return PAGE_DOWN;
    case 127: /* Ctrl-Backspace on BIOS and raw Concurrent keyboards. */
        return 0;
    }
    return c;
}

/* Fold ASCII consistently on every console. Preserve high bytes. */
void caseTable(unsigned char *table)
{
    int i;
    for (i = 0; i < 256; ++i)
        table[i] = i >= 'a' && i <= 'z' ? i - 'a' + 'A' : i;
}
