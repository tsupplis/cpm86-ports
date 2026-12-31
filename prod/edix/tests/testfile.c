/* Document, editing and file cases with injected allocation and I/O failures.
 * The argument names one case and the Python driver supplies its fixture.
 * Shared by EDIT and EDIX. testplat.c supplies what the systems do not share. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "edcore.h"
#include "edview.h"
#include "edcmd.h"
#include "docfile.h"
#include "screen.h"
#include "testplat.h"

static int allocations, fail_alloc, fail_close, fail_write;
static int fail_read;
static const void *fail_row;
static int deny_growth;
static editor_view view;

#define FIXTURE "B:EDIT.TXT"

/* Deliver the bytes before the failure, then set the stream's error bit. A short read alone looks like a normal end of file. */
size_t tread(void *p, size_t size, size_t n, FILE *f)
{
    if (fail_read) {
        n = fread(p, size, fail_read - 1, f);
        fail_read = 0;
        setReadError(f);
        return n;
    }
    return fread(p, size, n, f);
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
int tcls(FILE *f)
{
    int result = fclose(f);
    if (fail_close && --fail_close == 0)
        return EOF;
    return result;
}
size_t twr(const void *p, size_t size, size_t n, FILE *f)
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
        need(editorState()->dirty == (n > 1) && editorState()->marked && !strcmp(editorLine(0).chars, "first") &&
                 !strcmp(editorLine(1).chars, "last"),
             "cut kept text and selection");
        fail_alloc = 0;
        need(applyEdit(CTRL_KEY('V'), s) && editorRows() == 1 &&
                 !strcmp(editorLine(0).chars, "ffst"), "cut kept prior clipboard");
        need(undoEdit() && editorState()->marked && editorState()->dirty, "restore selection after paste");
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
    for (n = 0; n < 5; ++n) {
        editorMark(0); /* end the typing run */
        need(applyEdit('x', selected()), "advance undo history");
    }
    need(applyEdit(CTRL_KEY('V'), selected()) && editorLine(0).chars[5] == 'f',
         "paste after cut undo entry expired");
}

static void diskText(const char *text)
{
    need(writeText(FIXTURE, text), "external write");
}

static void expectText(const char *text)
{
    need(holdsText(FIXTURE, text), "disk contents");
}

/* The document's own file is replaced without a question. */
static void saveAgain(void)
{
    diskText("other");
    need(editorSave() == 1, "clean save");
    expectText("other");
    need(applyEdit('x', selected()) && editorState()->dirty, "edit");
    need(editorSave() == 1 && !editorState()->dirty, "replace own file");
    expectText("xfirst");
    need(undoEdit() && editorState()->dirty, "undo after save is an edit");
    need(applyEdit('x', selected()) && applyEdit('y', selected()) && editorSave() == 1, "second save");
    expectText("xyfirst");
    need(!unlink("B:EDIT.TXT"), "delete the file");
    need(applyEdit('z', selected()) && applyEdit(BACKSPACE_KEY, selected()), "edit back to original bytes");
    need(editorSave() == 1, "recreate the file");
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
    need(!editorOpen("B:*.TXT", 1) && editorSaveAs("B:*.TXT") == SAVE_OTHER_NAME &&
         !strcmp(editorState()->filename, "B:EDIT.TXT") && !editorState()->dirty,
         "invalid names leave the document intact");
    need(editorSaveAs("B:COPY.TXT") == 1, "save unchanged copy");
    need(applyEdit('X', selected()), "type before open");
    need(!editorOpen("B:BAD.TXT", 0) && editorState()->dirty && editorState()->cx == 1 &&
             !strcmp(editorState()->filename, "B:COPY.TXT") && !strcmp(editorLine(0).chars, "Xfirst"),
         "partial open kept document");
    fail_write = 1;
    need(!editorSaveAs("B:NEW.TXT") && editorState()->dirty && !strcmp(editorState()->filename, "B:COPY.TXT"),
         "failed save as kept name and edits");
    need(undoEdit() && editorState()->dirty && !strcmp(editorLine(0).chars, "first"),
         "failed open and save kept undo");

    need(applyEdit('X', selected()) && editorSave() == 1, "save edit");
    need(undoEdit() && editorState()->dirty && editorSave() == 1, "save after undo");
    need(applyEdit('Y', selected()), "edit before save as");
    need(!editorSaveAs("B:COPY.TXT") && overwritePending(), "confirm save as");
    need(!editorSaveAs("B:EDIT.TXT") && overwritePending(), "confirmation bound to path");
    need(editorSaveAs("B:EDIT.TXT") == 1 && !editorState()->dirty, "confirm same version");
    expectText("Yfirst");
    need(undoEdit() && editorState()->dirty && editorSave() == 1, "undo after save as");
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
    int i, at, length = editorLine(0).size;
    for (i = 0; i < 3; ++i) {
        at = length / 2 * i;
        editorPlace(editorState()->cy, at);
        need(applyEdit('z', selected()), "type in long line");
        editorPlace(editorState()->cy, 1);
        allocations = 0;
        fail_alloc = 1;
        need(undoEdit() && !allocations && editorState()->cx == at && editorState()->dirty &&
                 editorLine(0).size == length && strspn(editorLine(0).chars, "a") == (unsigned)length,
             "undo typed byte without allocation");
        fail_alloc = 0;
    }
}

/* One Undo removes a run of typing. Anything else done in between, even a
 * move back to the same place, starts a new entry. */
static void typeText(const char *s)
{
    while (*s)
        need(applyEdit(*s++, selected()), "type run");
}

static void typingRuns(void)
{
    const editor_state *doc = editorState();
    typeText("abc");
    need(undoEdit() && !strcmp(editorLine(0).chars, "first") && doc->dirty && emptyHistory(),
         "one entry for a run");
    typeText("ab");
    editorStepByte(-1);
    editorStepByte(1);
    typeText("cd");
    need(undoEdit() && !strcmp(editorLine(0).chars, "abfirst") && doc->cx == 2, "move ends run");
    typeText("e");
    need(undoEdit() && !strcmp(editorLine(0).chars, "abfirst"), "undo ends run");
    need(editorSave() == 1, "save during run");
    typeText("x");
    need(undoEdit() && doc->dirty && !strcmp(editorLine(0).chars, "abfirst"), "save ends run");
    need(undoEdit() && doc->dirty && emptyHistory(), "run before save");

    selectText(0, 0, 0, 5);
    typeText("new");
    need(!strcmp(editorLine(0).chars, "new") && undoEdit() && doc->marked &&
         !strcmp(editorLine(0).chars, "first") && emptyHistory(), "run replacing a selection");

    /* Seventeen displaced bytes need a second block. The unchanged f and
     * the append at the line end must not lose any original text. */
    editorMark(0); /* undo restored the selection */
    editorPlace(0, 5);
    typeText("0123456789abcdef");
    need(applyEdit(INSERT_KEY, selected()), "overwrite on");
    editorPlace(0, 0);
    typeText("Xirst");
    typeText("ABCDEFGHIJKLMNOP");
    need(editorLine(0).size == 21, "overwrite in place");
    allocations = 0;
    fail_alloc = 1;
    need(undoEdit() && !allocations && !strcmp(editorLine(0).chars, "first0123456789abcdef"),
         "undo overwrite run without allocation");
    fail_alloc = 0;
    editorPlace(0, 20);
    typeText("YZ");
    need(editorLine(0).size == 22 && undoEdit() && undoEdit() &&
         !strcmp(editorLine(0).chars, "first0123456789abcdef"), "overwrite then append");
    editorPlace(0, 0);
    typeText("1");
    allocations = 0;
    fail_alloc = 1;
    typeText("2");
    fail_alloc = 0;
    need(undoEdit() && !strcmp(editorLine(0).chars, "1irst0123456789abcdef") && undoEdit() &&
         !strcmp(editorLine(0).chars, "first0123456789abcdef"), "full heap splits run");
    need(applyEdit(INSERT_KEY, selected()) && undoEdit() && emptyHistory(), "remaining entry");
}

static void press(int key, int times)
{
    while (times--)
        need(applyEdit(key, selected()), "repeated key");
}

/* Repeated Backspace or Del is one Undo. Changing direction, typing and
 * joining lines each start a new entry. */
static void erasingRuns(void)
{
    const editor_state *doc = editorState();
    editorPlace(0, 5);
    press(BACKSPACE_KEY, 3);
    need(!strcmp(editorLine(0).chars, "fi") && undoEdit() && doc->cx == 5 && doc->dirty &&
         !strcmp(editorLine(0).chars, "first") && emptyHistory(), "one entry for Backspace");
    editorPlace(0, 1);
    press(DEL_KEY, 3);
    need(!strcmp(editorLine(0).chars, "ft") && undoEdit() && doc->cx == 1 && doc->dirty &&
         !strcmp(editorLine(0).chars, "first") && emptyHistory(), "one entry for Del");

    editorPlace(0, 2);
    press(BACKSPACE_KEY, 1);
    press(DEL_KEY, 2);
    need(!strcmp(editorLine(0).chars, "ft") && undoEdit() &&
         !strcmp(editorLine(0).chars, "frst") && undoEdit() && emptyHistory(), "direction ends run");
    editorPlace(0, 5);
    typeText("ab");
    press(BACKSPACE_KEY, 3);
    typeText("c");
    need(!strcmp(editorLine(0).chars, "firsc") && undoEdit() &&
         !strcmp(editorLine(0).chars, "firs") && undoEdit() &&
         !strcmp(editorLine(0).chars, "firstab") && undoEdit() && emptyHistory(),
         "typing and erasing stay apart");
    editorPlace(0, 5);
    press(BACKSPACE_KEY, 1);
    editorStepByte(-1);
    editorStepByte(1);
    press(BACKSPACE_KEY, 1);
    need(undoEdit() && !strcmp(editorLine(0).chars, "firs") && undoEdit() && emptyHistory(),
         "move ends erase run");

    /* Eighteen erased bytes need a second block in the undo entry. */
    editorPlace(0, 0);
    typeText("0123456789abcdef");
    editorPlace(0, 18);
    press(BACKSPACE_KEY, 18);
    allocations = 0;
    fail_alloc = 1;
    need(!strcmp(editorLine(0).chars, "rst") && undoEdit() && !allocations && doc->cx == 18 &&
             !strcmp(editorLine(0).chars, "0123456789abcdeffirst"),
         "undo long run without allocation");
    fail_alloc = 0;
    need(undoEdit() && !strcmp(editorLine(0).chars, "first") && emptyHistory(), "undo typing before run");

    editorPlace(0, 5);
    press(BACKSPACE_KEY, 1);
    allocations = 0;
    fail_alloc = 1;
    press(BACKSPACE_KEY, 1);
    fail_alloc = 0;
    need(!strcmp(editorLine(0).chars, "fir") && undoEdit() &&
         !strcmp(editorLine(0).chars, "firs") && undoEdit() && emptyHistory(),
         "full heap splits erase run");

    /* Erase "st", the line break, then "r" from the two lines. */
    editorPlace(0, 3);
    need(applyEdit(ENTER_KEY, selected()), "split");
    editorPlace(1, 2);
    press(BACKSPACE_KEY, 4);
    need(!strcmp(editorLine(0).chars, "fi") && undoEdit() &&
         !strcmp(editorLine(0).chars, "fir") && editorRows() == 1 && undoEdit() &&
         editorRows() == 2 && !editorLine(1).size && undoEdit() &&
         !strcmp(editorLine(1).chars, "st") && undoEdit() && emptyHistory(), "join is separate");

    /* Splitting shrinks the row, so undoing the run has to grow it again. */
    editorPlace(0, 0);
    press(DEL_KEY, 4);
    need(applyEdit(ENTER_KEY, selected()) && undoEdit(), "rebuild row");
    deny_growth = 1;
    if (!undoEdit()) {
        need(!strcmp(editorLine(0).chars, "t") && doc->dirty, "failed undo kept text");
        deny_growth = 0;
        need(undoEdit(), "retry undo of run");
    }
    deny_growth = 0;
    need(!strcmp(editorLine(0).chars, "first") && doc->dirty && emptyHistory(), "restore run");
}

/* Fail the optional growth, then both requests. The fallback must accept
 * the byte when possible and preserve the existing undo entry on failure. */
static void typingGrowth(void)
{
    int i;
    need(applyEdit('a', selected()), "initial byte");
    editorMark(0); /* end the typing run */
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
    need(editorSave() == SAVE_OTHER_NAME && editorState()->dirty &&
         !*editorState()->filename && !overwritePending(), "untitled save needs a name");
}

/* The fixture is one line of 'a' bytes, longer than the 256 match starts
 * that a backward search examines at a time. */
static void reverseSearch(void)
{
    const editor_state *doc = editorState();
    unsigned char fold[256];
    int i, length = editorLine(0).size, edge = length - 256;
    for (i = 0; i < 256; ++i)
        fold[i] = (unsigned char)i;
    fold[0x82] = 'a';
    need(edge > 256, "long line");
    need(findOccurrence("aa", NULL, 0, length, -1) && doc->cx == length - 2, "last complete hit");
    need(findOccurrence("aa", NULL, 0, doc->cx - 1, -1) && doc->cx == length - 3, "overlap");
    need(findOccurrence("aa", NULL, 0, 0, -1) && doc->cx == 0, "inclusive lower bound");
    need(findOccurrence("\202a", fold, 0, -1, -1) && doc->cx == length - 2, "folded wrap");
    need(!findOccurrence("az", NULL, 0, 0, -1) && doc->cx == length - 2, "miss kept caret");

    /* The insertion makes the line one byte longer. The last 256 starts for
     * a two-byte match then begin at edge, just after the only hit. */
    editorPlace(0, edge);
    need(applyEdit(0x82, selected()), "insert DOS byte at boundary");
    need(findOccurrence("a\202", NULL, 0, length + 1, -1) && doc->cx == edge - 1,
         "match spans search blocks");
    need(findOccurrence("\202", NULL, 0, edge - 1, -1) && doc->cx == edge, "wrap to sparse match");
    editorPlace(0, 1);
    need(applyEdit(0x82, selected()), "insert earlier match");
    need(findOccurrence("\202", NULL, 0, 20, -1) && doc->cx == 1,
         "bounded prefix excludes later match");
    need(undoEdit() && undoEdit() && doc->dirty, "restore long line");
}

/* A deleted byte fits in the undo entry. Even a full heap must allow
 * Backspace, Delete and their immediate undo on the same line. */
static void deleteBytes(void)
{
    const editor_state *doc = editorState();
    editorPlace(0, 0);
    need(applyEdit(BACKSPACE_KEY, selected()) && emptyHistory(), "start of document");
    editorPlace(1, 4);
    need(applyEdit(DEL_KEY, selected()) && emptyHistory(), "end of document");
    need(applyEdit(CTRL_KEY('K'), selected()) && doc->overwrite &&
         applyEdit(INSERT_KEY, selected()) && !doc->overwrite && emptyHistory(),
         "both mode keys use the same command");
    editorPlace(0, 2);
    allocations = 0;
    fail_alloc = 1;
    need(applyEdit(BACKSPACE_KEY, selected()) && doc->cx == 1 &&
         !strcmp(editorLine(0).chars, "frst"), "backspace on full heap");
    need(applyEdit(DEL_KEY, selected()) && doc->cx == 1 &&
         !strcmp(editorLine(0).chars, "fst"), "delete on full heap");
    need(undoEdit() && doc->cx == 1 && !strcmp(editorLine(0).chars, "frst"),
         "undo forward delete");
    need(undoEdit() && doc->cx == 2 && doc->dirty &&
         !strcmp(editorLine(0).chars, "first") && !allocations, "undo backspace");
    selectText(0, 2, 0, 3);
    need(applyEdit(DEL_KEY, selected()) && !strcmp(editorLine(0).chars, "fist") &&
         undoEdit() && doc->marked && doc->ax == 2 && doc->cx == 3 &&
         !allocations, "selected byte and anchor restored");
    editorMark(0);
    fail_alloc = 0;

    selectText(0, 4, 0, 1);
    need(applyEdit(BACKSPACE_KEY, selected()) && !strcmp(editorLine(0).chars, "ft") &&
         undoEdit() && doc->marked && doc->cx == 1 && doc->ax == 4,
         "backspace restores reversed selection");
    need(applyEdit(ENTER_KEY, selected()) && editorRows() == 3 &&
         !strcmp(editorLine(0).chars, "f") && !strcmp(editorLine(1).chars, "t") &&
         undoEdit() && editorRows() == 2, "split in place of selection");
    need(applyEdit('X', selected()) && !strcmp(editorLine(0).chars, "fXt") &&
         undoEdit() && !strcmp(editorLine(0).chars, "first") && doc->dirty &&
         emptyHistory(), "type in place of selection");
    editorMark(0);

    /* A later edit can replace the shortened row with an exact-size
     * allocation. Undo must then grow it safely or remain retryable. */
    editorPlace(0, 1);
    need(applyEdit(DEL_KEY, selected()) && applyEdit(ENTER_KEY, selected()) &&
         undoEdit() && !strcmp(editorLine(0).chars, "frst"), "rebuilt row");
    editorPlace(1, 1);
    deny_growth = 1;
    if (!undoEdit()) {
        need(doc->cy == 1 && doc->cx == 1 && !strcmp(editorLine(0).chars, "frst"),
             "failed byte undo preserved caret and text");
        deny_growth = 0;
        need(undoEdit(), "retry byte undo");
    }
    deny_growth = 0;
    need(doc->dirty && doc->cy == 0 && doc->cx == 1 &&
         !strcmp(editorLine(0).chars, "first") && emptyHistory(), "restore rebuilt row");

    need(applyEdit(0x82, selected()), "type code-page byte");
    allocations = 0;
    fail_alloc = 1;
    need(applyEdit(BACKSPACE_KEY, selected()) && undoEdit() &&
         (unsigned char)editorLine(0).chars[1] == 0x82 && undoEdit() &&
         !allocations && doc->dirty && emptyHistory(), "undo code-page byte");
    fail_alloc = 0;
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
        need(emptyHistory() && editorState()->dirty && editorState()->cx == 5 && !editorState()->cy && editorRows() == 2 &&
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
    need(doc->marked && doc->cy == 2 && doc->cx == 1 &&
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
    need(undoEdit() && !allocations && doc->overwrite && doc->dirty &&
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

/* Refuse each allocation of a two-line load in turn. */
static void loadMemory(void)
{
    int n;
    for (n = 1; n <= 4; ++n) {
        allocations = 0;
        fail_alloc = n;
        need(!editorOpen(FIXTURE, 1) && !strcmp(editorOpenError(), "Not enough memory."),
             "partial load rejected");
    }
    fail_alloc = 0;
    need(editorOpen(FIXTURE, 1) && editorRows() == 2, "load after failures");
}

static void loadErrors(void)
{
    fail_read = 10;
    need(!editorOpen(FIXTURE, 1) && !strcmp(editorOpenError(), "Cannot read the file."),
         "read failure");
    fail_close = 1;
    need(!editorOpen(FIXTURE, 1) && !strcmp(editorOpenError(), "Cannot read the file."),
         "close failure");
    need(!editorOpen("B:NONE.TXT", 0) && !strcmp(editorOpenError(), "File not found."),
         "missing file");
    need(!editorOpen("B:*.TXT", 0) && !strcmp(editorOpenError(), "Invalid filename."),
         "invalid name");
    need(editorOpen(FIXTURE, 1) && editorRows() == 2, "load after failures");
}

/* The driver searches for the largest file that loads. */
static void capacity(void)
{
    if (!editorOpen(FIXTURE, 1)) {
        puts(editorOpenError());
        exit(2);
    }
}

/* Refuse memory during editing, then save with no allocation at all. A
 * failed close or write must leave the document dirty. */
static void saveAfterFailures(void)
{
    int fault = fail_close || fail_write, closing = fail_close, writing = fail_write;
    fail_close = fail_write = 0;
    need(editorRows() == 2 && !strcmp(editorLine(1).chars, "last"), "complete load");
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
    fail_close = closing;
    fail_write = writing;
    allocations = 0;
    fail_alloc = 1;
    need(editorSave() == !fault && !allocations, "save without allocating");
    need(!editorState()->dirty == !fault, "dirty retained on failed save");
}

static void saveCloseError(void)
{
    fail_close = 1;
    saveAfterFailures();
}

static void saveWriteError(void)
{
    fail_write = 1;
    saveAfterFailures();
}

static void largeCut(void)
{
    int length;
    selectText(0, 0, editorRows() - 1, editorLine(editorRows() - 1).size);
    need(applyEdit(CTRL_KEY('X'), selected()) && editorRows() == 1, "large cut");
    need(applyEdit(CTRL_KEY('V'), selected()), "large paste");
    /* Replace the clipboard while Undo still owns the cut text. */
    selectText(0, editorLine(0).size, 0, 0);
    need(copySelection(selected()), "replace clipboard after paste");
    need(undoEdit(), "undo large paste");
    need(undoEdit(), "undo cut after clipboard replacement");
    editorMark(0);
    editorPlace(0, 0);
    length = editorLine(0).size;
    need(applyEdit(CTRL_KEY('V'), selected()) && editorLine(0).size == 2 * length &&
             !memcmp(editorLine(0).chars, editorLine(0).chars + length, length),
         "clipboard survives undo");
    need(undoEdit(), "undo clipboard probe");
    need(editorSave() == 1, "save restored large cut");
}

static void splitLongLine(void)
{
    int i, length = editorLine(0).size;
    for (i = 0; i < 100; ++i) {
        editorPlace(editorState()->cy, i % 2);
        need(applyEdit(ENTER_KEY, selected()), "repeated long line split");
    }
    need(editorRows() == 101 && editorLine(100).size == length - 50, "split contents");
    need(editorSave() == 1, "save split file");
}

static void saveNewFile(void)
{
    need(editorSave() == 1, "save new empty file");
    expectText("");
}

static void newNameTaken(void)
{
    diskText("appeared");
    need(!editorSave() && overwritePending(), "new name occupied");
    expectText("appeared");
    need(editorSave() == 1, "confirm replacement of new file");
    expectText("");
}

static void replaceFailures(void)
{
    int n;
    need(editorRows() == 2, "replace source");
    need(findOccurrence("aa", NULL, 1, 0, -1) && !editorState()->cy && !editorState()->cx,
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
    need(undoEdit() && editorState()->dirty && editorLine(0).eol == 2 && emptyHistory(),
         "one undo entry");
    need(!strcmp(editorLine(0).chars, "aa") && !strcmp(editorLine(1).chars, "a"), "restore text");
    need(replaceAll("a", "", NULL) && editorSave() == 1, "save global deletion");
}

/* The second row has at least 1,024 matches. Growing each to 33 bytes
 * passes the line limit after the first row was already prepared. */
static void oversizeReplace(void)
{
    int length = editorLine(1).size;
    need(length >= 1024 && !replaceAll("a", "012345678901234567890123456789012", NULL),
         "oversize row rejected");
    need(!editorState()->dirty && emptyHistory() && !strcmp(editorLine(0).chars, "a") &&
             editorLine(1).size == length,
         "oversize preserves all rows");
}

/* Cases marked raw test loading itself. The others start with the fixture
 * open. A missing fixture opens as an empty document. CP/M passes
 * arguments in upper case. */
static const struct {
    char *name;
    void (*run)(void);
    int raw;
} cases[] = {
    {"LOADMEM", loadMemory, 1},
    {"LOADERR", loadErrors, 1},
    {"CAPACITY", capacity, 1},
    {"SAVE", saveAfterFailures, 0},
    {"SAVECLOS", saveCloseError, 0},
    {"SAVEWRIT", saveWriteError, 0},
    {"RESAVE", saveAgain, 0},
    {"NEWFILE", saveNewFile, 0},
    {"NEWTAKEN", newNameTaken, 0},
    {"SWITCH", switchDocuments, 0},
    {"CLIPFAIL", clipboardFailures, 0},
    {"LARGECUT", largeCut, 0},
    {"TYPING", typingRuns, 0},
    {"ERASE", erasingRuns, 0},
    {"GROWTH", typingGrowth, 0},
    {"UNDOTYPE", undoTyping, 0},
    {"DELETE", deleteBytes, 0},
    {"UNDOFAIL", undoFailures, 0},
    {"SPLIT", splitLongLine, 0},
    {"SEARCH", reverseSearch, 0},
    {"REPLACE", replaceFailures, 0},
    {"OVERSIZE", oversizeReplace, 0},
    {"WRAP", wrappedColumns, 0},
    {"REVIEW", editingModes, 0}
};

int main(int argc, char **argv)
{
    unsigned i;
    need(argc == 2, "case argument");
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        if (!strcmp(argv[1], cases[i].name)) {
            if (!cases[i].raw)
                need(editorOpen(FIXTURE, 1), "load fixture");
            cases[i].run();
            puts("TEST PASS");
            return 0;
        }
    need(0, "unknown test case");
    return 1;
}
