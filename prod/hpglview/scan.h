#ifndef SCAN_H
#define SCAN_H

#include "plot.h"

/* One byte of lookahead allows a mnemonic to terminate a parameter list.
 * Poll even inside long labels and unsupported commands. */
typedef struct {
    FILE *file;
    int (*cancel)(void);
    int ch, left, terminator, print_end;
    const char *error;
} scan_t;

void scan_start(scan_t *s, FILE *file, int (*cancel)(void));
int scan_command(scan_t *s, char *name);
int scan_pe_byte(scan_t *s);
int scan_number(scan_t *s, double *value);
const char *scan_dt(scan_t *s);
const char *scan_label(scan_t *s, char *buf, int size);
void scan_skip(scan_t *s, const char *name);

#endif
