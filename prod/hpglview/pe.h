#ifndef PE_H
#define PE_H

#include "scan.h"

/* A decoder lives for one PE instruction. Each successful read returns
 * either a pen selection or one complete point in current user units. */
typedef struct {
    int bits;
    double scale;
    int flags;
    int pen, absolute, down;
    double x, y;
} pe_t;

enum { PE_END, PE_PEN, PE_POINT };

void pe_start(pe_t *pe);
int pe_next(pe_t *pe, scan_t *s);

#endif
