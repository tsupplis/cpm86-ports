/* Facts about the IBM PC and the system that runs on it. */
#ifndef HOST_H
#define HOST_H

unsigned host_ticks(void);      /* low word of the 18.2 Hz tick counter */
int host_color(void);           /* the active display is on a color controller */
int host_concurrent(void);      /* the processor is shared with other tasks */
void host_idle(void);           /* leaves the processor to them for a tick */
int host_output_eats_keys(void);    /* normal console output loses typed keys */

#endif
