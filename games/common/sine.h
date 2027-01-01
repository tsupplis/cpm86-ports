/* Sines of angles of 65536 to the turn. */
#ifndef SINE_H
#define SINE_H

int sine(unsigned angle);       /* -32767 .. 32767 */
#define cosine(angle) sine((angle) + 16384u)

#endif
