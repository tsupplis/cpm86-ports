/* Angles of 65536 to the turn, and shifts that round towards zero. */
#ifndef SINE_H
#define SINE_H

int sine(unsigned angle);       /* -32767 .. 32767 */
#define cosine(angle) sine((angle) + 16384u)
int part(int v, int places);    /* v / 2^places, rounded towards zero */

#endif
