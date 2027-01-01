/* Division by a power of two that rounds towards zero, as a shift of a
 * negative number does not. */
#ifndef PART_H
#define PART_H

int part(int v, int places);            /* v / 2^places; v above -32768 */
long part_long(long v, int places);     /* v above -2^31 */

#endif
