#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <ctype.h>
#include <string.h>
#include "sheet.h"
#include "fsave.h"

static int write_cells(FILE *f)
{
    int row;
    unsigned cursor;
    char expr[512],decoded[TEXTLEN+1],*p;
    Cell c;
    fputs("ID;PSHEET\n",f);
    for(row=0;row<ROWS;row++) {
        cursor=0;
        while(cell_next(row,&cursor,&c)) {
            fprintf(f,"C;Y%d;X%d;",row+1,c.col+1);
            if(c.kind==FORMULA) {
                if(!convert_expr(c.text,expr,sizeof(expr),1,row,c.col)) return 0;
                if(!convert_expr(expr,decoded,sizeof(decoded),0,row,c.col)) return 0;
                fprintf(f,"E%s",expr);
            } else if(c.kind==NUMBER) fprintf(f,"K%s",c.text);
            else {
                fputs("K\"",f);
                for(p=c.text;*p;p++) {
                    if(*p==';' || *p=='"') fputc(*p,f);
                    fputc(*p,f);
                }
                fputc('"',f);
            }
            fputs("\n",f);
        }
    }
    fputs("E\n",f);
    return !ferror(f);
}

const char *save_sheet(char *name)
{
    char tmp[FS_NAME];
    FILE *f=fs_create(tmp,sizeof(tmp),name);
    int ok;
    if(!f) return "Cannot create temporary file";
    ok=write_cells(f);
    if(fclose(f)!=0 || !ok) { remove(tmp); return "Cannot write worksheet"; }
    if(fs_commit(tmp,name,NULL,NULL)!=1) return "Cannot install worksheet";
    return NULL;
}

static int coordinate(char *s,int limit)
{
    int n=0;
    if(!isdigit(*s)) return -1;
    while(isdigit(*s)) {
        n=n*10+(*s++-'0');
        if(n>limit) return -1;
    }
    return *s?-1:n-1;
}

/* Compact doubled field separators before interpreting the field. */
static char *field(char **next)
{
    char *start=*next,*src=start,*dst=start;
    while(*src) {
        if(*src==';') {
            src++;
            if(*src!=';') break;
        }
        *dst++=*src++;
    }
    *dst=0; *next=src;
    return start;
}

static int record(char *line,int *row,int *col)
{
    char *item,*val=NULL,*expr=NULL,*p;
    int n=0;
    Cell c;
    memset(&c,0,sizeof(c));
    while(*line) {
        item=field(&line);
        switch(*item) {
        case 'X': *col=coordinate(item+1,COLS); break;
        case 'Y': *row=coordinate(item+1,ROWS); break;
        case 'K': val=item+1; break;
        case 'E': expr=item+1; break;
        default: return 0;
        }
    }
    if(*row<0 || *col<0) return 0;
    if(expr) {
        c.kind=FORMULA;
        if(!convert_expr(expr,c.text,sizeof(c.text),0,*row,*col)) return 0;
    } else if(val && *val=='"') {
        c.kind=LABEL;
        for(p=val+1;*p;p++) {
            if(*p=='"') {
                if(!p[1]) break;
                if(*++p!='"') return 0;
            }
            if(n==TEXTLEN) return 0;
            c.text[n++]=*p;
        }
        if(*p!='"') return 0;
    } else if(val && strlen(val)<=TEXTLEN && number(val,&c.value)) {
        c.kind=NUMBER; strcpy(c.text,val);
    } else return !val;
    return cell_put(*row,*col,&c);
}

static const char *read_sheet(char *name)
{
    FILE *f=fopen(name,"r");
    char line[600],*end;
    int header=0,done=0,row=0,col=0;
    if(!f) return "Cannot open worksheet";
    while(fgets(line,sizeof(line),f)) {
        end=strpbrk(line,"\r\n\032");
        if(end) *end=0;
        else if(!feof(f)) break;
        if(!header) { if(strncmp(line,"ID;",3)) break; header=1; }
        else if(!strcmp(line,"E")) { done=1; break; }
        else if(!strncmp(line,"C;",2)) { if(!record(line+2,&row,&col)) break; }
        else if(strncmp(line,"F;",2) && strncmp(line,"B;",2) && strncmp(line,"P;",2)) break;
    }
    fclose(f);
    if(!done) { cells_clear(); return "Invalid or unsupported SYLK worksheet"; }
    recalc(); return NULL;
}


const char *load_sheet(char *name)
{
    FILE *f;
    char tmp[FS_NAME];
    const char *error;
    int ok,fd;
    if(!cells_used()) return read_sheet(name);
    f=fs_create(tmp,sizeof(tmp),name);
    if(!f) return "Cannot reserve rollback file";
    if(fclose(f)!=0 || (fd=open(tmp,O_WRONLY))<0) {
        remove(tmp); return "Cannot open rollback file";
    }
    ok=cells_backup(fd);
    if(close(fd)!=0 || !ok) { remove(tmp); return "Cannot back up worksheet"; }
    cells_clear();
    error=read_sheet(name);
    if(error) {
        fd=open(tmp,O_RDONLY);
        ok=fd>=0 && cells_restore(fd);
        if(fd>=0) close(fd);
        if(!ok) {
            cells_clear();
            fprintf(stderr,"Rollback file retained at %s\n",tmp);
            return "Restore failed; reopen the last saved worksheet";
        }
    }
    remove(tmp);
    return error;
}
