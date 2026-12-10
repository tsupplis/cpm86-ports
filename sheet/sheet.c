#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "conio.h"
#include "sheet.h"

static int row, col, dirty;
static char filename[16];

static void grid(void)
{
    int r,c,top=row/12*12,left=col/6*6;
    char field[80];
    Cell cell;
    clrscr();
    printf("    ");
    for(c=left;c<COLS && c<left+6;c++) printf(" %10c",'A'+c);
    putchar('\n');
    for(r=top;r<ROWS && r<top+12;r++) {
        printf("%3d ",r+1);
        for(c=left;c<COLS && c<left+6;c++) {
            cell_get(r,c,&cell);
            if(cell.kind==NUMBER || cell.kind==FORMULA) {
                if(cell.state==READY) sprintf(field,"%.7g",cell.value);
                else strcpy(field,cell.state==CIRCLE?"#CYCLE":"#ERROR");
            } else strcpy(field,cell.text);
            field[10]=0;
            printf("%c%10s",r==row && c==col?'*':' ',field);
        }
        putchar('\n');
    }
    cell_get(row,col,&cell);
    printf("%c%d  %s%s\n",'A'+col,row+1,cell.kind==FORMULA?"=":"",cell.text);
}

static int go(char *s)
{
    int c=toupper(*s++)-'A',r=0;
    if(c<0 || c>=COLS || !isdigit(*s)) return 0;
    while(isdigit(*s)) {
        r=r*10+(*s++-'0');
        if(r>ROWS) return 0;
    }
    if(*s || r<1) return 0;
    row=r-1; col=c;
    return 1;
}

int main(int argc,char **argv)
{
    char line[128],*arg,*s;
    const char *message="";
    int ch;
    Cell cell;
    if(!cells_open()) { puts("SHEET requires its reserved EXTRA group"); return 1; }
    if(argc>1) {
        if(strlen(argv[1])>=sizeof(filename)) return 1;
        strcpy(filename,argv[1]);
        message=load_sheet(filename);
        if(message) { puts(message); return 1; }
    }
    for(;;) {
        grid();
        if(message) puts(message);
        printf("Entry or /command (/help): "); fflush(stdout);
        if(!fgets(line,sizeof(line),stdin)) return dirty?1:0;
        s=strpbrk(line,"\r\n");
        if(!s) {
            while((ch=getchar())!='\n' && ch!=EOF) ;
            message="Line too long"; continue;
        }
        *s=0; message="";
        memset(&cell,0,sizeof(cell));
        if(!*line) { if(row<ROWS-1) row++; continue; }
        if(*line=='/') {
            arg=line+1;
            while(*arg && *arg!=' ') { *arg=tolower(*arg); arg++; }
            if(*arg) { *arg++=0; while(*arg==' ') arg++; }
            s=line+1;
            if(!strcmp(s,"quit!") || (!dirty && !strcmp(s,"quit"))) break;
            if(!strcmp(s,"quit")) message="Save first or use /quit! to discard changes";
            else if(!strcmp(s,"goto")) { if(!go(arg)) message="Use /goto A1 through Z255"; }
            else if(!strcmp(s,"left")) { if(col) col--; }
            else if(!strcmp(s,"right")) { if(col<COLS-1) col++; }
            else if(!strcmp(s,"up")) { if(row) row--; }
            else if(!strcmp(s,"down")) { if(row<ROWS-1) row++; }
            else if(!strcmp(s,"load") || !strcmp(s,"l")) {
                if(dirty) message="Save first, or quit and discard changes";
                else if(!*arg || strlen(arg)>=sizeof(filename)) message="Use /load FILE.SLK";
                else if(!(message=load_sheet(arg))) {
                    strcpy(filename,arg); row=col=0; message="Loaded";
                }
            } else if(!strcmp(s,"save") || !strcmp(s,"s")) {
                if(!*arg) arg=filename;
                if(!*arg || strlen(arg)>=sizeof(filename)) message="Use /save FILE.SLK";
                else if(!(message=save_sheet(arg))) {
                    if(arg!=filename) strcpy(filename,arg);
                    dirty=0; message="Saved";
                }
            } else if(!strcmp(s,"clear")) { cell.kind=BLANK; cell.text[0]=0; }
            else message="/goto A1  /left /right /up /down  /clear  /load FILE.SLK  /save FILE.SLK  /quit";
            if(strcmp(s,"clear")) continue;
        } else {
            s=line;
            if(*s=='=') { cell.kind=FORMULA; s++; }
            else if(*s=='\'') { cell.kind=LABEL; s++; }
            else cell.kind=number(s,&cell.value)?NUMBER:LABEL;
            if(strlen(s)>TEXTLEN) { message="Cell entry exceeds 70 characters"; continue; }
            strcpy(cell.text,s);
        }
        cell.state=READY;
        if(!cell_put(row,col,&cell)) message="Worksheet full";
        else { dirty=1; recalc(); }
    }
    return 0;
}
