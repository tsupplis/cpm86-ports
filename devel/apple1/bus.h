#ifndef BUS_H
#define BUS_H
/* The devices and memory behind the CPU and the tape loader. The program that
 * links them supplies both functions. Values are bytes, 0 to 255. Reads are
 * only for page D0: the CPU reads the rest from its segment. */
unsigned bus_read(unsigned address);
void bus_write(unsigned address, unsigned value);
#endif
