/* Facts about the IBM PC and the system that runs on it. */
#ifndef RKHOST_H
#define RKHOST_H

unsigned host_ticks(void);      /* low word of the 18.2 Hz tick counter */
int host_color(void);           /* the active display is on a color controller */
int host_concurrent(void);      /* the processor is shared with other tasks */

#endif
