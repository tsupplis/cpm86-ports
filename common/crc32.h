#ifndef CRC32_H
#define CRC32_H

/* Add count bytes to a reflected CRC-32 (polynomial EDB88320h). Start with
 * ~0UL; the complement of the last value is the usual published checksum. */
void crc32_add(unsigned long *crc, const char *data, unsigned count);

#endif
