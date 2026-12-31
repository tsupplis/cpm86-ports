# IMGVIEW for CP/M-86

Run `IMGVIEW B:PHOTO.BMP` or `IMGVIEW B:LOGO.PCX` with a drive-qualified
or local 8.3 filename. Press any key to close a displayed image. During
loading, Esc, Q or Ctrl-C cancels the operation.

## Supported images

- Windows BMP with uncompressed 4-bit or 8-bit indexed pixels and a 40,
  108 or 124 byte DIB header. Both bottom-up and top-down layouts work.
- Run-length encoded PCX with four 1-bit planes or one 8-bit plane.
  Indexed 8-bit files require a 0Ch marker and 768 palette bytes after
  the raster.

True-color images and compressed BMP files are unsupported.

| Adapter | 16-color image | 256-color image |
| --- | --- | --- |
| EGA with at least 128 KB | 640 x 350 | 640 x 350, reduced to 16 colors |
| VGA | 640 x 480 | 320 x 200 |

Images are centered at their original pixel dimensions or reduced to fit
using nearest-neighbor sampling. EGA approximates colors from its 64-color
palette. The darkest source color supplies the margins. Concurrent CP/M
requires an XIOS with the corresponding graphics capability.

## Sample images

Copy either sample from `bmp/` to a data disk along with `IMGVIEW.CMD`.
These two AI-generated illustrations are local examples and are omitted
from the release disks.

- `IMGVIEW BEACON.BMP` displays a 560 x 350 lighthouse in 16 colors.
- `IMGVIEW ALPINE.BMP` displays a 320 x 200 train scene in 256 colors.

## Build and tests

Run `make` with Aztec C 4.3 and the repository's local util.lib and headers
including `gfx_color_caps()` and `gfx_scanline()`. Only `IMGVIEW.CMD` is
needed at runtime.

- `make test` exercises the native file reader with emu2. A test-only
  display checks decoded rows against known indices. The production CMD
  handles command-line tests and malformed PCX cases. The test display
  also exercises malformed BMP files.
- `make test-pce` checks the production CMD on CP/M-86 1.1 and Concurrent
  CP/M-86 3.1 with both adapters. It compares rendered frames, checks margins and
  dismissal with A, Space and Esc, and verifies text recovery after an
  invalid run, missing palette or truncated BMP raster.

## Memory and file layout

The readers accept dimensions up to 4096 x 4096 and at most 4096 bytes
per decoded row, including padding. They share one row buffer. BMP rows are
read directly into it and drawn in file order. The 4-bit reader expands
packed pixels in place. PCX data is read in 1 KB blocks.

For 256-color PCX on VGA, the viewer copies the original indices directly
to video memory in a single pass. The display stays black until the trailing
palette has been read and validated. EGA needs the palette before drawing,
so it counts the encoded rows first and rewinds for display. Both paths
locate the palette independently of CP/M record padding. Bytes missing
within a padded final record cannot always be distinguished from valid data.
