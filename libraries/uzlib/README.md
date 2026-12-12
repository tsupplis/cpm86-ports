# uzlib

A streaming raw DEFLATE decoder for Aztec C 4.3 on CP/M-86. Run `make`
here to build `uzlib.lib`. Include `uzlib.h` and link the application
object before `uzlib.lib`. These two files ship on the second library disk.

## Calling the decoder

`uz_inflate(read_byte, write_chunk, context, window, capacity)` decodes
one stream. Both callbacks receive the caller's context. The reader returns
one byte (0–255) or -1 on exhaustion or failure. The writer receives a
borrowed span of bytes and returns zero on success. A successful decode
consumes the byte containing the last block's end and leaves any subsequent
bytes for the caller.

Supply a writable window of 1–32,768 bytes in the normal data group.
A 1 KiB window, for example, accepts streams whose matches reach back at
most 1 KiB. A longer match returns `UZ_WINDOW`. Use 32 KiB to accept the
maximum DEFLATE distance. The same window buffers output. The writer is
called when the window fills and once for any remaining bytes on success.
It may already have received output when decoding fails. To impose a total
output limit, have the writer check its byte budget before accepting a chunk.

The decoder handles stored, fixed-Huffman and dynamic-Huffman blocks.
Its input begins at the raw payload. Container headers, checksums and
compression are outside this API. Return codes are declared in `uzlib.h`.

## Footprint and verification

The decoder allocates its tables on the stack and takes no heap storage.
The Huffman tables and temporary arrays together occupy about 1 KiB on
the 8086, in addition to the caller's window and call frames. With
`-Osize -squeeze`, linking the decoder into a minimal Aztec CP/M-86 client
added 2,164 code bytes and 20 initialized data bytes. The CMD grew by
2,208 bytes including alignment.

`make test` links a test client and checks its output under emu2 against
desktop-generated reference data, including maximum-length stored blocks,
wraparound, truncated input and caller I/O failures.

Adapted from Joergen Ibsen and Paul Sokolovsky's inflate implementation at
revision `6d60d651a4499a64f2e5b21b4cc08d98cb84b5c1`. This port uses its
own callback API and 16-bit window arithmetic. [Upstream source](https://github.com/pfalcon/uzlib/tree/6d60d651a4499a64f2e5b21b4cc08d98cb84b5c1)
and [license](LICENSE.md).
