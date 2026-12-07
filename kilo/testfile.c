/* File operations with allocation and I/O failures, without terminal input. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int allocations, fail_alloc, fail_close, fail_write, fail_rename;
static int fail_read, read_error;
static int test_getc(FILE *f)
{
    if (fail_read && --fail_read==0) { read_error=1; return EOF; }
    return getc(f);
}
static int test_ferror(FILE *f)
{
    return read_error || ferror(f);
}
static void *test_malloc(size_t n)
{
    if (++allocations==fail_alloc) return NULL;
    return malloc(n);
}
static void *test_realloc(void *p, size_t n)
{
    if (++allocations==fail_alloc) return NULL;
    return realloc(p,n);
}
static int test_close(FILE *f)
{
    int result = fclose(f);
    if (fail_close && --fail_close==0) return EOF;
    return result;
}
static size_t test_write(const void *p, size_t size, size_t n, FILE *f)
{
    if (fail_write) { fail_write=0; return 0; }
    return fwrite(p,size,n,f);
}
static int test_rename(const char *a, const char *b)
{
    if (fail_rename && --fail_rename==0) return -1;
    return rename(a,b);
}
#define malloc test_malloc
#define realloc test_realloc
#define fclose test_close
#define fwrite test_write
#define rename test_rename
#undef getc
#undef ferror
#define getc test_getc
#define ferror test_ferror
#define main kilo_main
#include "kilo.c"
#include "fsave.c"
#undef main
#undef malloc
#undef realloc
#undef fclose
#undef fwrite
#undef rename

static void need(int ok, char *message)
{
    if (!ok) { printf("FAIL: %s\n",message); exit(1); }
}

/* Feed the same lookahead queue as BDOS, then exercise the normal key path. */
static void keys(const char *input)
{
    getch_off = 0;
    getch_size = strlen(input);
    memcpy(getch_buffer,input,getch_size);
    while (getch_size) editorProcessKeypress(0);
}

static void editFailures(void)
{
    int op, n, x, y;
    for (op=0; op<5; ++op) {
        y = op==1 ? 1 : op==4 ? E.numrows : 0;
        x = op==1 || op==4 ? 0 : 2;
        E.cx=x;
        E.cy=y;
        for (n=1; n<=2; ++n) {
            allocations=0;
            fail_alloc=n;
            if (op==0 || op==4) editorInsertChar('!');
            else if (op==3) editorInsertNewline();
            else editorDelChar();
            need(allocations==n && E.cx==x && E.cy==y,"failed edit kept cursor");
            need(!E.dirty && E.numrows==2,"failed edit kept document state");
            need(!strcmp(E.row[0].chars,"first") && !strcmp(E.row[0].render,"first") &&
                 !strcmp(E.row[1].chars,"last") && !strcmp(E.row[1].render,"last"),
                 "failed edit kept text and display");
        }
    }
    fail_alloc=0;
    E.cx=2; E.cy=0;
    editorInsertNewline();
    need(E.numrows==3 && !strcmp(E.row[0].render,"fi") &&
         !strcmp(E.row[1].render,"rst"),"split after refused edit");
    editorDelChar();
    need(E.numrows==2 && !strcmp(E.row[0].chars,"first"),"rejoin");
}

static void clipTests(void)
{
    int n;
    /* Backward selection: "rst", the line break, and "la". */
    E.cy=1; E.cx=2;
    keys("\002\033A\003");
    need(!E.dirty && clipboard && !strcmp(clipboard,"rst\nla"),"copy backward");
    E.cy=1; E.cx=2; keys("\002\033A");
    for (n=1; n<=4; ++n) {
        allocations=0; fail_alloc=n;
        keys("\030");
        need(!E.dirty && marking && E.numrows==2 && !strcmp(clipboard,"rst\nla") &&
             !strcmp(E.row[0].chars,"first") && !strcmp(E.row[1].chars,"last"),"cut rollback");
    }
    fail_alloc=0; keys("\030");
    need(E.numrows==1 && !strcmp(E.row[0].chars,"fist"),"cut joined rows");
    for (n=1; n<=5; ++n) {
        allocations=0; fail_alloc=n;
        keys("\026");
        need(E.cx==2 && E.numrows==1 && !strcmp(E.row[0].chars,"fist"),"paste rollback");
    }
    fail_alloc=0; keys("\026");
    need(E.numrows==2 && !strcmp(E.row[0].chars,"first") && !strcmp(E.row[1].chars,"last"),"paste multiline");
    keys("\002\033A!"); /* Replace the same backward selection. */
    need(E.numrows==1 && !strcmp(E.row[0].chars,"fi!st"),"type over selection");
    keys("\002\033D\026\023"); /* Replace ! with clipboard, then save. */
}

static void coordinates(void)
{
    allocations=0; fail_alloc=1;
    keys("\006X\r");
    need(!allocations && E.cx==1 && E.cy==0 && !E.dirty,"find source byte without heap");
    fail_alloc=0;
    keys("!");
    need(!strcmp(E.row[0].chars,"\t!XYZ"),"type at accepted match");
    keys("\033B\032"); /* down, end */
    editorRefreshScreen();
    need(E.cx==100 && E.cy==1,"end of wide line");
    keys("\033A");
    need(E.cy==1 && E.cx==20,"up within wrapped line");
    keys("\033B");
    need(E.cy==1 && E.cx==100,"down within wrapped line");
    keys("\006X\033");
    need(E.cx==100 && E.cy==1,"Find cancel restores viewport");
    keys("\033C\010"); /* next row, backspace */
    editorRefreshScreen();
    need(E.cy==1 && E.cx==100 && E.cy==1 && E.numrows==3,"wide join cursor");
    need(!strcmp(E.row[1].chars+E.cx,"follow") && !strcmp(E.row[2].chars,"keep"),
         "join preserved following rows");
    keys("!\023");
    need(!E.dirty,"save edited coordinates");
}

static void saveConflict(int mode)
{
    FILE *fp;
    const char *external = mode==29 ? "first\r\nlast\032OTHER" : "other";
    if (mode==27) {
        need(unlink(E.filename)==0,"external deletion");
    } else {
        fp=fopen(E.filename,"w");
        need(fp!=NULL,"external writer open");
        need(fwrite(external,1,strlen(external),fp)==strlen(external) &&
             !fclose(fp),"external write");
    }
    if (mode==25)
        need(editorSave()==0 && !E.dirty,"clean save after external change");
    editorInsertChar('!');
    need(E.dirty && editorSave()!=0 && E.dirty,"conflict kept edits");
    need(strstr(E.statusmsg,"Disk file changed")!=NULL,"conflict reported");
}

int main(int argc, char **argv)
{
    int mode, result;
    need(argc==2,"mode argument");
    mode=atoi(argv[1]);
    if (mode>=10 && mode<=16) fail_alloc=mode-9;
    if (mode==17) fail_alloc=133; /* 65th row, rendered text */
    if (mode==18) fail_alloc=134; /* row directory growth */
    if (mode==19) fail_alloc=3; /* growth of the line buffer */
    if (mode==20) fail_close=1; /* close of the input file */
    if (mode==21) fail_read=10; /* read failure in the second line */
    initEditor();
    result=editorOpen(mode==30 ? "B:FS0000.TMPX" : "B:EDIT.TXT");
    if (mode>=23) {
        need(result==0,"open test document");
        switch (mode) {
        case 23: editFailures(); break;
        case 31: clipTests(); break;
        case 24: coordinates(); break;
        case 25: case 26: case 27: case 29: saveConflict(mode); break;
        case 30: /* long extension aliases the first 8.3 scratch name */
        case 28:
            need(!E.numrows && editorSave()==0,"create empty file");
            editorInsertChar('1');
            need(editorSave()==0,"first edit after creation");
            editorInsertChar('2');
            need(editorSave()==0,"second save uses updated baseline");
            break;
        }
    } else if (mode==22) {
        need(result==0 && !E.dirty,"clean load");
        fail_write=1;
        need(editorSave()==0 && fail_write,"clean save performs no write");
    } else if (mode>=10) {
        need(result<0,"failed load rejected");
        if (fail_alloc) need(allocations==fail_alloc,"reached injected allocation failure");
    } else {
        need(result==0 && E.numrows==2,"complete load with CP/M EOF");
        need(!strcmp(E.row[1].chars,"last"),"ignore stale tail after marker");
        memcpy(E.row[0].chars,"saved",5);
        E.dirty=1;
        fail_close=mode==1;
        fail_write=mode==2;
        fail_rename=mode==3 ? 2 : 0;
        allocations=0; fail_alloc=1;
        result=editorSave();
        need(allocations==0,"save allocates no document copy");
        need(result==(mode!=0),"save result");
        need((E.dirty!=0)==(mode!=0),"dirty retained on failed save");
    }
    puts("KILO PASS");
    return 0;
}
