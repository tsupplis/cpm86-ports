#ifndef SCREEN_H
#define SCREEN_H
/* Input adapters return bytes directly. Extended keys start above 255. */
#define CTRL_KEY(letter) ((letter) & 31)
enum editor_key {
    BACKSPACE_KEY = 8,
    TAB_KEY = 9,
    ENTER_KEY = 13,
    ESC_KEY = 27,
    ARROW_LEFT = 256,
    ARROW_RIGHT,
    ARROW_UP,
    ARROW_DOWN,
    DEL_KEY,
    HOME_KEY,
    END_KEY,
    PAGE_UP,
    PAGE_DOWN,
    HELP_KEY,
    MARK_KEY,
    UNDO_KEY,
    WORD_LEFT,
    WORD_RIGHT,
    INSERT_KEY
};

/* The adapter may OR this flag into a movement key to extend a selection. */
#define SELECT_KEY 512
/* Fill all 256 entries for a folded search, indexed by unsigned input byte. */
void caseTable(unsigned char *table);
/* Return nonzero on success. rows excludes status and prompt. Coordinates start at zero. */
int screenOpen(int *rows, int *cols);
/* Borrow length bytes, then pad with blanks. Highlight columns [first,last),
 * including trailing blanks for a selected newline. attr is 7 or 0x70 (reverse). */
void screenLine(int row, const char *text, int length, int attr, int first, int last);
/* Move the text in rows first through last up by count rows, or down if count
 * is negative. The exposed rows are blank. At least one row must remain. */
void screenScroll(int first, int last, int count);
/* End the frame and flush any buffered output before reading the next key. */
void screenCursor(int row, int col);
/* Force the next frame to repaint after output from outside the renderer. */
void screenInvalidate(void);
void screenClose(void);
/* Nonzero if a key is ready, so that editorReadKey would not wait. */
int screenKeyWaiting(void);
int editorReadKey(void);
#endif
