#ifndef UZLIB_H
#define UZLIB_H

/* Aztec port of uzlib. Decode one raw DEFLATE stream synchronously. */
#define UZ_OK       0
#define UZ_INPUT   -1  /* Input ended before the final block was complete. */
#define UZ_DATA    -2  /* Invalid block, code or back-reference. */
#define UZ_WINDOW  -3  /* A match needs more history than supplied. */
#define UZ_OUTPUT  -4  /* The output callback failed. */
#define UZ_ARG     -5  /* Missing callback/buffer or capacity outside 1..32768. */

typedef int (*uz_reader)(void *context);   /* Return 0..255 or -1 on failure. */
typedef int (*uz_writer)(void *context, const unsigned char *data, unsigned size);

/* The caller owns the writable history window for the entire call. The
 * writer borrows each chunk until it returns, returning zero on success.
 * Earlier chunks may have been delivered when an error is returned. */
int uz_inflate(uz_reader read_byte, uz_writer write_chunk, void *context,
               unsigned char *window, unsigned capacity);

#endif
