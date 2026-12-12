/* EDIX bindings shared by the CP/M console and the DOS BIOS console. */
#include "edkeys.h"

/* Concurrent XIOS encodes keypad and function keys as scan | 0x80.
 * BIOS reports the same scans in AH for extended keys. Keep keypad Delete
 * equivalent to the CP/M console's DEL byte (delete left). */
int editorScanKey(int scan)
{
    switch (scan) {
    case 0x3b: return HELP_KEY;
    case 0x47: return HOME_KEY;
    case 0x48: return ARROW_UP;
    case 0x49: return PAGE_UP;
    case 0x4b: return ARROW_LEFT;
    case 0x4d: return ARROW_RIGHT;
    case 0x4f: return END_KEY;
    case 0x50: return ARROW_DOWN;
    case 0x51: return PAGE_DOWN;
    case 0x53: return BACKSPACE_KEY;
    }
    return 0;
}

static int readKey(void)
{
    int c = screenReadKey();
    switch (c) {
    case CTRL_KEY('B'):
        return MARK_KEY;
    case CTRL_KEY('U'):
        return UNDO_KEY;
    case CTRL_KEY('A'):
        return SAVE_AS;
    case CTRL_KEY('D'):
        return FIND_FOLDED;
    case CTRL_KEY('E'):
        return DEL_KEY;
    case 10:
        return PAGE_DOWN;
    case CTRL_KEY('N'):
        return FIND_NEXT;
    case CTRL_KEY('P'):
        return FIND_PREV;
    case CTRL_KEY('T'):
        return REPLACE_FOLDED;
    case CTRL_KEY('Z'):
        return END_KEY;
    case 127:
        return BACKSPACE_KEY;
    }
    return c;
}

int editorReadKey(void)
{
    int key = readKey();
    return key == CTRL_KEY('G') ? HELP_KEY : key;
}

/* Fold ASCII consistently on every console. Preserve high bytes. */
void caseTable(unsigned char *table)
{
    int i;
    for (i = 0; i < 256; ++i)
        table[i] = i >= 'a' && i <= 'z' ? i - 'a' + 'A' : i;
}

/* Translate prompt keys
 * separately because Ctrl-S saves and Ctrl-G opens help in the document. */
int editorReadSearchKey(void)
{
    int key = readKey();
    switch (key) {
    case CTRL_KEY('S'):
        return TOGGLE_CASE;
    case CTRL_KEY('G'):
    case CTRL_KEY('Q'):
        return ESC_KEY;
    case CTRL_KEY('L'):
        return HELP_KEY;
    }
    return key;
}
