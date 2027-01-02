#ifndef CPU_H
#define CPU_H
/* An NMOS 6502 without undocumented opcodes. It works directly on a 64K
 * segment. Reads in page D0 and writes from D000 up go through bus.h. */

/* Name the segment, once, before any other call. */
void cpu_open(unsigned segment);
/* Start at the address in the reset vector, FFFC. */
void cpu_reset(void);
/* Execute this many instructions, at most 65534. */
void cpu_run(unsigned count);
#endif
