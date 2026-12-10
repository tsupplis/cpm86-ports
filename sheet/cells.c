/* Rows occupy adjacent spans in the loader-owned EXTRA group. Only the
 * row boundaries live in DATA. Records are sorted by column, with four
 * header bytes, an optional native double, and unpadded source text. */
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include "cmdseg.h"
#include "sheet.h"

static cmdseg group;
static unsigned long start[ROWS+1];

int cells_open(void)
{
    return cmdseg_open(&group, CMD_EXTRA, CMD_RDWR) == 0 &&
           cmdseg_size(&group) >= 65520UL;
}

void cells_clear(void) { memset(start, 0, sizeof(start)); }
unsigned long cells_used(void) { return start[ROWS]; }

/* Failure here means the loader view or the row index is inconsistent.
 * Capacity is checked before a mutation, so this is never a full sheet. */
static void transfer(unsigned long pos, void *data, unsigned size, int write)
{
    long done;
    if (cmdseg_seek(&group, pos) == 0) {
        if (write) done = cmdseg_write(&group, data, size);
        else done = cmdseg_read(&group, data, size);
        if (done == (long)size) return;
    }
    fputs("SHEET: invalid worksheet storage\n", stderr);
    exit(1);
}

static int size_of(unsigned char *h)
{
    return 4 + h[2] + (h[1] == LABEL ? 0 : sizeof(double));
}

static unsigned long locate(int row, int col, unsigned char *h)
{
    unsigned long p = start[row];
    while (p < start[row+1]) {
        transfer(p, h, 4, 0);
        if (h[0] >= col) break;
        p += size_of(h);
    }
    return p;
}

static void unpack(unsigned long p, unsigned char *h, Cell *c)
{
    c->col=h[0]; c->kind=h[1]; c->state=h[3]; c->value=0;
    p += 4;
    if (c->kind != LABEL) {
        transfer(p, &c->value, sizeof(double), 0);
        p += sizeof(double);
    }
    transfer(p, c->text, h[2], 0);
    c->text[h[2]]=0;
}

void cell_get(int row, int col, Cell *c)
{
    unsigned char h[4];
    unsigned long p=locate(row,col,h);
    if (p < start[row+1] && h[0]==col) unpack(p,h,c);
    else { memset(c,0,sizeof(*c)); c->col=col; }
}

int cell_next(int row, unsigned *cursor, Cell *c)
{
    unsigned char h[4];
    unsigned long p=start[row]+*cursor;
    if (p>=start[row+1]) return 0;
    transfer(p,h,4,0);
    unpack(p,h,c);
    *cursor += size_of(h);
    return 1;
}

/* Cursor points to the start of the formula record in this row. */
void cell_result(int row, unsigned cursor, int state, double value)
{
    unsigned char s=state;
    unsigned long p=start[row]+cursor+3;
    transfer(p,&s,1,1);
    transfer(p+1,&value,sizeof(value),1);
}

static void move_tail(unsigned long from, int delta)
{
    unsigned char buf[256];
    unsigned long left=cells_used()-from, p;
    unsigned n;
    while (left) {
        n=left>sizeof(buf) ? sizeof(buf) : (unsigned)left;
        p=delta>0 ? from+left-n : from;
        transfer(p,buf,n,0);
        transfer(p+delta,buf,n,1);
        if (delta<0) from+=n;
        left-=n;
    }
}

int cell_put(int row, int col, Cell *c)
{
    unsigned char h[4];
    unsigned long p=locate(row,col,h), data;
    int old=0, size, delta, i;
    if (p<start[row+1] && h[0]==col) old=size_of(h);
    h[0]=col; h[1]=c->kind; h[2]=strlen(c->text); h[3]=c->state;
    size=c->kind==BLANK ? 0 : size_of(h);
    delta=size-old;
    if (delta>0 && cells_used()+(unsigned)delta>65520UL) return 0;
    if (delta) {
        move_tail(p+old,delta);
        for (i=row+1;i<=ROWS;++i) start[i]+=delta;
    }
    if (size) {
        transfer(p,h,4,1);
        data=p+4;
        if (c->kind!=LABEL) {
            transfer(data,&c->value,sizeof(double),1);
            data+=sizeof(double);
        }
        transfer(data,c->text,h[2],1);
    }
    return 1;
}

/* Private rollback image for a failed load. It lives only for that load. */
int cells_backup(int fd)
{
    unsigned char block[256];
    unsigned long p=0, left=cells_used();
    unsigned n;
    if (write(fd,start,sizeof(start))!=sizeof(start)) return 0;
    while (left) {
        n=left>sizeof(block) ? sizeof(block) : (unsigned)left;
        transfer(p,block,n,0);
        if (write(fd,block,n)!=n) return 0;
        p+=n; left-=n;
    }
    return 1;
}

int cells_restore(int fd)
{
    unsigned char block[256];
    unsigned long p=0, left;
    unsigned n;
    if (read(fd,start,sizeof(start))!=sizeof(start)) return 0;
    left=cells_used();
    if (left>65520UL) return 0;
    while (left) {
        n=left>sizeof(block) ? sizeof(block) : (unsigned)left;
        if (read(fd,block,n)!=n) return 0;
        transfer(p,block,n,1);
        p+=n; left-=n;
    }
    return 1;
}
