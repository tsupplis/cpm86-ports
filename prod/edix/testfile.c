/* File operations with allocation and I/O failures, without terminal input. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "editor.h"
#include "screen.h"

static int allocations, fail_alloc, fail_close, fail_write;
static int fail_read;
static const void *fail_row;
static int deny_growth;
static editor_view view;

/* The runtime's ferror is a macro. Inject a read failure and report the
 * error separately so that the loader cannot mistake it for a normal EOF. */
static int read_error;

int t_get(FILE *f)
{
    if (fail_read && --fail_read == 0) {
        read_error = 1;
        return EOF;
    }
    return getc(f);
}

int t_error(FILE *f)
{
    return read_error || ferror(f);
}

void *t_alloc(size_t n)
{
    if (++allocations == fail_alloc)
        return NULL;
    return malloc(n);
}
void *tgrow(void *p, size_t n)
{
    if (fail_row && p == fail_row) {
        fail_row = NULL;
        return NULL;
    }
    if (++allocations == fail_alloc || deny_growth)
        return NULL;
    return realloc(p, n);
}
int tclose(FILE *f)
{
    int result = fclose(f);
    if (fail_close && --fail_close == 0)
        return EOF;
    return result;
}
size_t twrite(const void *p, size_t size, size_t n, FILE *f)
{
    if (fail_write) {
        fail_write = 0;
        return 0;
    }
    return fwrite(p, size, n, f);
}

static void need(int ok, char *message)
{
    if (!ok) {
        printf("FAIL: %s\n", message);
        exit(1);
    }
}

static void selectText(int y, int x, int endy, int endx)
{
    editorPlace(y, x);
    editorMark(1);
    editorPlace(endy, endx);
}

static void clipboardFailures(void)
{
    selection s;
    int n;
    selectText(0, 0, 0, 1);
    s = selected();
    need(copySelection(s), "initial clipboard");
    selectText(1, 2, 0, 1);
    s = selected();
    /* Two rows copied, one replacement row prepared. */
    for (n = 1; n <= 6; ++n) {
        fail_alloc = n;
        allocations = 0;
        need(!applyEdit(CTRL_KEY('X'), s), "cut allocation refused");
        need(!editorState()->dirty && editorState()->marked && !strcmp(editorLine(0).chars, "first") &&
                 !strcmp(editorLine(1).chars, "last"),
             "cut kept text and selection");
        fail_alloc = 0;
        need(applyEdit(CTRL_KEY('V'), s) && editorRows() == 1 &&
                 !strcmp(editorLine(0).chars, "ffst"), "cut kept prior clipboard");
        need(undoEdit() && editorState()->marked && !editorState()->dirty, "restore selection after paste");
    }
    need(applyEdit(CTRL_KEY('X'), s), "multiline cut");
    need(editorRows() == 1 && !strcmp(editorLine(0).chars, "fst"), "cut contents");
    s = selected();
    for (n = 1; n <= 3; ++n) {
        fail_alloc = n;
        allocations = 0;
        need(!applyEdit(CTRL_KEY('V'), s), "paste refused");
        need(editorRows() == 1 && !strcmp(editorLine(0).chars, "fst"), "paste kept text");
    }
    fail_alloc = 0;
    need(applyEdit(CTRL_KEY('V'), s), "paste after failure");
    need(editorSave() == 1, "save restored file");

    /* Evict the cut from Undo. The clipboard still owns its text. */
    selectText(0, 0, 0, 1);
    need(applyEdit(CTRL_KEY('X'), selected()), "cut first byte");
    for (n = 0; n < 5; ++n)
        need(applyEdit('x', selected()), "advance undo history");
    need(applyEdit(CTRL_KEY('V'), selected()) && editorLine(0).chars[5] == 'f',
         "paste after cut undo entry expired");
}

static void diskText(const char *text)
{
    FILE *fp = fopen("B:EDIT.TXT", "w");
    need(fp != NULL, "open external writer");
    need(fputs(text, fp) != EOF && fclose(fp) == 0, "external write");
    /* Aztec pads the last record. Give the fixture its declared byte length
     * on kernels that support it, just as an exact-length writer would. */
    need(fs_setlength("B:EDIT.TXT", (long)strlen(text)), "external file length");
}

static void expectText(const char *text)
{
    char buffer[64];
    FILE *fp = fopen("B:EDIT.TXT", "r");
    unsigned length = strlen(text);
    long bytes;
    need(fs_length("B:EDIT.TXT", &bytes) && (bytes < 0 || bytes == (long)length),
         "logical file length");
    need(fp != NULL && (!length || (fread(buffer, 1, length, fp) == length &&
             !memcmp(buffer, text, length))) && !ferror(fp),
         "disk contents");
    need(!fclose(fp), "close sample");
}

static void saveChanges(void)
{
    diskText("other");
    need(editorSave() == 1, "clean save");
    expectText("other");
    need(applyEdit('x', selected()), "edit");
    need(!editorSave() && overwritePending() && editorState()->dirty, "changed on disk");
    expectText("other");
    diskText("third");
    need(!editorSave() && overwritePending() && editorState()->dirty, "confirmation version changed");
    expectText("third");
    need(editorSave() == 1 && !editorState()->dirty, "confirm latest version");
    expectText("xfirst");
    need(applyEdit('y', selected()), "second edit");
    need(editorSave() == 1, "new saved baseline");
    expectText("xyfirst");
    need(!unlink("B:EDIT.TXT"), "external deletion");
    need(applyEdit('z', selected()) && applyEdit(BACKSPACE_KEY, selected()),
         "edit back to original bytes");
    need(!editorSave() && overwritePending(), "deleted since load");
    need(editorSave() == 1, "confirm recreation");
    expectText("xyfirst");
}

/* Empty history is a successful command with its own status. */
static int emptyHistory(void)
{
    editorMessage("");
    return undoEdit() && !strcmp(editorState()->message, "Nothing to undo.");
}

/* Exercise file operations directly, without the keyboard loop to repair
 * state. Both existing destinations start with identical bytes. */
static void switchDocuments(void)
{
    view.height = 23;
    view.width = 80;
    need(editorSaveAs("B:COPY.TXT") == 1, "save unchanged copy");
    need(applyEdit('X', selected()), "type before open");
    need(!editorOpen("B:BAD.TXT", 0) && editorState()->dirty && editorState()->cx == 1 &&
             !strcmp(editorState()->filename, "B:COPY.TXT") && !strcmp(editorLine(0).chars, "Xfirst"),
         "partial open kept document");
    fail_write = 1;
    need(!editorSaveAs("B:NEW.TXT") && editorState()->dirty && !strcmp(editorState()->filename, "B:COPY.TXT"),
         "failed save as kept name and edits");
    need(undoEdit() && !editorState()->dirty && !strcmp(editorLine(0).chars, "first"),
         "failed open and save kept undo baseline");

    need(applyEdit('X', selected()) && editorSave() == 1, "save edit");
    need(undoEdit() && editorState()->dirty && editorSave() == 1, "save after undo");
    need(applyEdit('Y', selected()), "edit before save as");
    need(!editorSaveAs("B:COPY.TXT") && overwritePending(), "confirm save as");
    need(!editorSaveAs("B:EDIT.TXT") && overwritePending(), "confirmation bound to path");
    need(editorSaveAs("B:EDIT.TXT") == 1 && !editorState()->dirty, "confirm same version");
    expectText("Yfirst");
    need(undoEdit() && editorState()->dirty && editorSave() == 1, "save as updated undo baseline");
    expectText("first");

    selectText(0, 1, 0, 0);
    need(copySelection(selected()) && applyEdit('z', selected()), "copy before open");
    need(editorOpen("B:COPY.TXT", 0) && emptyHistory() && !editorState()->dirty && !editorState()->marked &&
             view.width == 80 && view.height == 23, "open reset document and kept screen");
    need(applyEdit(CTRL_KEY('V'), selected()) && !strcmp(editorLine(0).chars, "ffirst"),
         "clipboard survived open");
}

/* Moving the caret must not change the location of the byte being undone. */
static void undoTyping(void)
{
    static const int position[] = {0, 1024, 2048};
    int i;
    for (i = 0; i < 3; ++i) {
        editorPlace(editorState()->cy, position[i]);
        need(applyEdit('z', selected()), "type in long line");
        editorPlace(editorState()->cy, 1);
        allocations = 0;
        fail_alloc = 1;
        need(undoEdit() && !allocations && editorState()->cx == position[i] && !editorState()->dirty &&
                 editorLine(0).size == 2048 && strspn(editorLine(0).chars, "a") == 2048,
             "undo typed byte without allocation");
        fail_alloc = 0;
    }
}

/* Fail the optional growth, then both requests. The fallback must accept
 * the byte when possible and preserve the existing undo entry on failure. */
static void typingGrowth(void)
{
    int i;
    need(applyEdit('a', selected()), "initial byte");
    allocations = 0;
    fail_alloc = 1;
    need(applyEdit('b', selected()) && allocations == 2, "retry exact growth");
    fail_alloc = 0;
    allocations = 0;
    deny_growth = 1;
    need(!applyEdit('c', selected()) && allocations == 2 &&
         !strcmp(editorLine(0).chars, "ab"), "both growth requests refused");
    deny_growth = 0;
    need(undoEdit() && !strcmp(editorLine(0).chars, "a"), "failed growth kept undo");
    allocations = 0;
    for (i = 0; i < 128; ++i)
        need(applyEdit('b', selected()), "continued typing");
    need(allocations < 16 && editorLine(0).size == 129, "amortized typing");
    need(applyEdit(ENTER_KEY, selected()) && applyEdit('c', selected()), "type after split");
    need(!strcmp(editorLine(1).chars, "c") && undoEdit() && undoEdit(), "restore split");
    need(replaceAll("b", "", NULL) && applyEdit('d', selected()) &&
             !strcmp(editorLine(0).chars, "ad"), "type after replace");
    need(editorOpen("", 1) && applyEdit('z', selected()) &&
             !strcmp(editorLine(0).chars, "z"), "type after reopening");
}

static void reverseSearch(void)
{
    unsigned char fold[256];
    int i;
    for (i = 0; i < 256; ++i)
        fold[i] = (unsigned char)i;
    fold[0x82] = 'a';
    need(findOccurrence("aa", NULL, 0, 2048, -1) && editorState()->cx == 2046, "last complete hit");
    need(findOccurrence("aa", NULL, 0, editorState()->cx - 1, -1) && editorState()->cx == 2045, "overlap");
    need(findOccurrence("aa", NULL, 0, 0, -1) && editorState()->cx == 0, "inclusive lower bound");
    need(findOccurrence("\202a", fold, 0, -1, -1) && editorState()->cx == 2046, "folded wrap");
    need(!findOccurrence("az", NULL, 0, 0, -1) && editorState()->cx == 2046, "miss kept caret");

    /* With 2,049 bytes the final 256 starts for a two-byte match begin
     * at 1,792. The only hit starts just before that boundary. */
    editorPlace(editorState()->cy, 1792);
    need(applyEdit(0x82, selected()), "insert byte at boundary");
    need(findOccurrence("a\202", NULL, 0, 2049, -1) && editorState()->cx == 1791,
         "match spans search blocks");
    need(findOccurrence("\202", NULL, 0, 1791, -1) && editorState()->cx == 1792,
         "wrap to sparse match");
    editorPlace(editorState()->cy, 1);
    need(applyEdit(0x82, selected()), "insert earlier match");
    need(findOccurrence("\202", NULL, 0, 20, -1) && editorState()->cx == 1,
         "bounded prefix excludes later match");
    need(undoEdit() && undoEdit() && !editorState()->dirty, "restore long line");
}

static void undoFailures(void)
{
    int i;
    editorPlace(editorState()->cy, editorLine(0).size);
    for (i = 1; i <= 5; ++i) {
        fail_alloc = i;
        allocations = 0;
        need(!applyEdit(DEL_KEY, selected()), "failed join");
        need(emptyHistory() && editorRows() == 2 && !editorState()->dirty, "failed edit kept history");
    }
    for (i = 1; i <= 3; ++i) {
        fail_alloc = 0;
        need(applyEdit(DEL_KEY, selected()), "join");
        need(!strcmp(editorLine(0).chars, "firstlast"), "joined contents");
        fail_alloc = i;
        allocations = 0;
        need(!undoEdit(), "failed undo");
        need(editorRows() == 1 && editorState()->dirty && !strcmp(editorLine(0).chars, "firstlast"),
             "failed undo kept edit");
        /* A single successful retry must exhaust the original entry. */
        fail_alloc = 0;
        need(undoEdit() && !strcmp(editorState()->message, "Undone."), "retry undo");
        need(emptyHistory() && !editorState()->dirty && editorState()->cx == 5 && !editorState()->cy && editorRows() == 2 &&
                 editorLine(0).eol == 2,
             "restored line break and cursor");
    }
    need(applyEdit(ENTER_KEY, selected()) && undoEdit(), "undo line split");
    need(applyEdit(BACKSPACE_KEY, selected()) && undoEdit(), "undo backspace");
    need(!strcmp(editorLine(0).chars, "first") && !strcmp(editorLine(1).chars, "last"),
         "original text after undo");
}

/* Count wrapped rows to the top of the single-line fixture. The first
 * Up also records the one-based preferred column of the end cursor. */
static int endsAt(int column)
{
    int cx = editorState()->cx, goal = view.goal, before, rows, ok;
    editorPlace(editorState()->cy, editorLine(0).size);
    view.goal = 0;
    for (rows = 0; rows <= column / view.width; ++rows) {
        before = editorState()->cx;
        editorMoveCursor(&view, ARROW_UP);
        if (editorState()->cx == before)
            break;
    }
    ok = rows * view.width + view.goal - 1 == column;
    editorPlace(editorState()->cy, cx);
    view.goal = goal;
    return ok;
}

/* A page move from the start lands on the requested wrapped row. */
static int byteAtCell(int cell)
{
    int cx = editorState()->cx, goal = view.goal, height = view.height, result;
    editorPlace(editorState()->cy, 0);
    view.goal = 1 + cell % view.width;
    view.height = cell / view.width;
    editorMoveCursor(&view, PAGE_DOWN);
    result = editorState()->cx;
    editorPlace(editorState()->cy, cx);
    view.goal = goal;
    view.height = height;
    return result;
}

static void wrappedColumns(void)
{
    view.width = 80;
    need(endsAt(1024), "initial columns");
    editorPlace(editorState()->cy, 512);
    need(applyEdit(TAB_KEY, selected()), "insert tab at checkpoint");
    need(endsAt(1032) && byteAtCell(516) == 512 && byteAtCell(520) == 513,
         "updated tab expansion");
    need(undoEdit() && endsAt(1024), "restore columns after undo");
    need(replaceAll("aa", "\t", NULL), "replace with tabs");
    need(endsAt(4096) && byteAtCell(2049) == 256, "replacement columns");
    need(undoEdit() && endsAt(1024), "restore columns after undo replace");
}

/* The fixture has three rows, with a blank row between the two runs
 * of matches. A preview must always refer to the unmodified source. */
static int decisions, stop_at;
static int chooseMatch(int length)
{
    static const int x[] = {10, 12, 0, 2};
    const editor_state *doc = editorState();
    need(decisions < 4 && length == 1 && doc->cx == x[decisions] &&
         doc->cy == (decisions < 2 ? 0 : 2) && !doc->marked, "preview position");
    ++decisions;
    if (decisions == stop_at)
        return MATCH_CANCEL;
    if (decisions == 2)
        return MATCH_SKIP;
    return decisions == 3 ? MATCH_REST : MATCH_YES;
}

static void checkOriginal(void)
{
    const editor_state *doc = editorState();
    need(editorRows() == 3 && !strcmp(editorLine(0).chars, "one_two,  a a") &&
         !editorLine(1).size && !strcmp(editorLine(2).chars, "a a"), "source unchanged");
    need(!doc->dirty && doc->marked && doc->cy == 2 && doc->cx == 1 &&
         doc->ay == 0 && doc->ax == 7, "selection restored");
}

static void editingModes(void)
{
    const editor_state *doc = editorState();
    int i;
    editorMoveCursor(&view, WORD_RIGHT);
    need(doc->cx == 10, "word skips punctuation");
    editorMoveCursor(&view, WORD_RIGHT);
    need(doc->cx == 12, "second word");
    editorMoveCursor(&view, WORD_RIGHT);
    need(doc->cy == 2 && !doc->cx, "skip blank line");
    editorMoveCursor(&view, WORD_LEFT);
    need(!doc->cy && doc->cx == 12, "reverse across lines");
    allocations = 0;
    fail_alloc = 1;
    need(applyEdit(INSERT_KEY, selected()) && doc->overwrite, "overwrite on");
    need(applyEdit(0x82, selected()) && doc->cx == 13 && editorLine(0).size == 13,
         "overwrite last byte");
    need(undoEdit() && !allocations && doc->overwrite && !doc->dirty &&
         editorLine(0).chars[12] == 'a', "allocation-free undo");
    fail_alloc = 0;
    editorPlace(0, 13);
    need(applyEdit('x', selected()) && editorLine(0).size == 14 && editorRows() == 3 &&
         undoEdit(), "overwrite at line end appends");
    selectText(0, 7, 2, 1);
    need(applyEdit('x', selected()) && !strcmp(editorLine(0).chars, "one_twox a") &&
         undoEdit(), "selection takes priority");
    checkOriginal();
    need(applyEdit(INSERT_KEY, selected()) && !doc->overwrite, "insert on");

    /* Refuse the skip map, then the row descriptor and output for each
     * changed row. The second row can fail after the first was prepared. */
    for (i = 1; i <= 5; ++i) {
        allocations = decisions = 0;
        fail_alloc = i;
        need(!replaceMatches("a", "aa", NULL, chooseMatch), "review allocation");
        checkOriginal();
    }
    fail_alloc = decisions = 0;
    stop_at = 3;
    need(replaceMatches("a", "aa", NULL, chooseMatch) && decisions == 3 &&
         !strcmp(doc->message, "Replace cancelled."), "cancel after two answers");
    checkOriginal();
    need(emptyHistory(), "cancel left no undo entry");
    stop_at = decisions = 0;
    need(replaceMatches("a", "aa", NULL, chooseMatch) && decisions == 3 &&
         !strcmp(editorLine(0).chars, "one_two,  aa a") &&
         !strcmp(editorLine(2).chars, "aa aa"), "review does not rescan output");
    need(undoEdit(), "undo reviewed replacements");
    checkOriginal();
    need(emptyHistory(), "one undo entry");
}

int main(int argc, char **argv)
{
    int mode, result;
    need(argc == 2, "mode argument");
    /* Modes are part of the Python driver's interface. Reject a mistyped
     * number before opening the fixture or reporting a passing test. */
    need(*argv[1] && strlen(argv[1]) <= 2 && strspn(argv[1], "0123456789") == strlen(argv[1]),
         "invalid test mode");
    mode = atoi(argv[1]);
    need(mode <= 2 || (mode >= 10 && mode <= 13) || mode == 16 || mode == 17 ||
         (mode >= 30 && mode <= 44 && mode != 35), "unknown test mode");
    if (mode >= 10 && mode <= 13)
        fail_alloc = mode - 9;
    if (mode == 16)
        fail_close = 1;
    if (mode == 17)
        fail_read = 10;
    result = editorOpen("B:EDIT.TXT", 1);
    if (mode == 44) {
        need(result, "word and review fixture");
        editingModes();
        puts("EDIX PASS");
        return 0;
    }
    if (mode == 43) {
        need(result, "empty document");
        typingGrowth();
        puts("EDIX PASS");
        return 0;
    }
    if (mode == 42) {
        need(result, "document switch fixture");
        switchDocuments();
        puts("EDIX PASS");
        return 0;
    }
    if (mode == 39) {
        int n;
        need(result && editorRows() == 2, "replace source");
        need(findOccurrence("aa", NULL, 1, 0, -1) && editorState()->cy == 0 && editorState()->cx == 0,
             "reverse search skips short row");
        for (n = 1; n <= 4; ++n) {
            allocations = 0;
            fail_alloc = n;
            need(!replaceAll("a", "bb", NULL), "allocation failure");
            need(!editorState()->dirty && emptyHistory() && !strcmp(editorLine(0).chars, "aa") &&
                     !strcmp(editorLine(1).chars, "a"),
                 "replace failure atomic");
        }
        fail_alloc = 0;
        need(replaceAll("a", "a", NULL) && emptyHistory(), "identical is no edit");
        need(replaceAll("a", "aa", NULL), "replace both lines");
        need(!strcmp(editorLine(0).chars, "aaaa") && !strcmp(editorLine(1).chars, "aa"),
             "non-overlapping replacements");
        need(undoEdit() && !editorState()->dirty && editorLine(0).eol == 2 && emptyHistory(), "one undo entry");
        need(!strcmp(editorLine(0).chars, "aa") && !strcmp(editorLine(1).chars, "a"), "restore text");
        need(replaceAll("a", "", NULL) && editorSave() == 1, "save global deletion");
        puts("EDIX PASS");
        return 0;
    }
    if (mode == 41) {
        need(result, "wrapped test line loaded");
        wrappedColumns();
        puts("EDIX PASS");
        return 0;
    }
    if (mode == 40) {
        need(result && !replaceAll("a", "012345678901234567890123456789012", NULL), "oversize row rejected");
        need(!editorState()->dirty && emptyHistory() && !strcmp(editorLine(0).chars, "a") &&
                 editorLine(1).size == 1024,
             "oversize preserves all rows");
        puts("EDIX PASS");
        return 0;
    }
    if (mode == 38) {
        need(result, "undo source loaded");
        undoFailures();
        puts("EDIX PASS");
        return 0;
    }
    if (mode >= 33 && mode <= 37) {
        int i;
        need(result, "load review fixture");
        switch (mode) {
        case 33:
            saveChanges();
            break;
        case 34:
            reverseSearch();
            undoTyping();
            for (i = 0; i < 100; ++i) {
                editorPlace(editorState()->cy, i % 2);
                need(applyEdit(ENTER_KEY, selected()), "repeated long line split");
            }
            need(editorRows() == 101 && editorLine(100).size == 1998, "split contents");
            need(editorSave() == 1, "save split file");
            break;
        case 36:
            need(editorSave() == 1, "save new empty file");
            expectText("");
            break;
        case 37:
            diskText("appeared");
            need(!editorSave() && overwritePending(), "new name occupied");
            expectText("appeared");
            need(editorSave() == 1, "confirm replacement of new file");
            expectText("");
            break;
        }
        puts("EDIX PASS");
        return 0;
    }
    if (mode == 31 || mode == 32) {
        selection s;
        need(result, "clipboard source loaded");
        if (mode == 31)
            clipboardFailures();
        else {
            int first_size;
            selectText(0, 0, editorRows() - 1, editorLine(editorRows() - 1).size);
            s = selected();
            need(applyEdit(CTRL_KEY('X'), s) && editorRows() == 1, "large cut");
            s = selected();
            need(applyEdit(CTRL_KEY('V'), s), "large paste");
            /* Replace the clipboard while Undo still owns the cut text. */
            selectText(0, editorLine(0).size, 0, 0);
            need(copySelection(selected()), "replace clipboard after paste");
            need(undoEdit(), "undo large paste");
            need(undoEdit(), "undo cut after clipboard replacement");
            editorMark(0);
            editorPlace(0, 0);
            first_size = editorLine(0).size;
            need(applyEdit(CTRL_KEY('V'), selected()) && editorLine(0).size == 2 * first_size &&
                     !memcmp(editorLine(0).chars, editorLine(0).chars + first_size, first_size),
                 "clipboard survives undo");
            need(undoEdit(), "undo clipboard probe");
            need(editorSave() == 1, "save restored large cut");
        }
        puts("EDIX PASS");
        return 0;
    }
    if (mode == 30)
        return result ? 0 : 2;
    if (mode >= 10) {
        need(!result, "partial load rejected");
    } else {
        need(result && editorRows() == 2, "complete load");
        need(!strcmp(editorLine(1).chars, "last"), "final line");
        editorPlace(editorState()->cy, editorLine(0).size);
        /* Fail the join itself after the undo snapshot succeeds. */
        fail_row = editorLine(0).chars;
        need(!applyEdit(DEL_KEY, selected()) && !fail_row, "failed join");
        need(editorRows() == 2 && editorState()->cx == editorLine(0).size, "join retained both rows");
        allocations = 0;
        fail_alloc = 1;
        need(!applyEdit('x', selected()), "failed insert");
        allocations = 0;
        need(!applyEdit(ENTER_KEY, selected()), "failed split");
        need(!strcmp(editorLine(0).chars, "first") && !editorState()->dirty, "original intact");
        fail_alloc = 0;
        need(replaceAll("first", "saved", NULL) && editorState()->dirty, "edit before save");
        fail_close = mode == 1;
        fail_write = mode == 2;
        allocations = 0;
        fail_alloc = 1;
        result = editorSave();
        need(allocations == 0, "save allocates no document copy");
        need(result == (mode == 0), "save result");
        need((editorState()->dirty != 0) == (mode != 0), "dirty retained on failed save");
    }
    puts("EDIX PASS");
    return 0;
}
