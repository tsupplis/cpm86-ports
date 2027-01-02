# DBF for CP/M-86

`dbf.lib` reads and writes dBASE III tables with character (C), numeric (N),
date (D) and logical (L) columns. `dbfdemo customers.dbf` lists the record
count and schema without modifying the table. The library uses the DBF header,
descriptor and tuple layout from Shapelib v1.6.1, with a small Aztec C API.
The implementation and MIT notices are local. [Upstream source](https://github.com/OSGeo/shapelib/blob/8e23c958f3dd1f5cc37139ce4f4e2824a84bc56a/dbfopen.c) · [License](LICENSE.md)

## Build

Run `make` to build the library and CP/M-86 and DOS 1 examples. Include
`dbf.h` and link the application object before `dbf.lib`. The library,
header, CP/M example and `dbflic.txt` ship on `libs-2.img` and in
`libs.zip`.

## Record access

A handle owns its file descriptor, schema and one record buffer. Record and
field numbers start at zero. Open with `dbf_open(&db, path, writable)`, or
supply the complete schema to `dbf_create(&db, path, fields, count)` to
create a new file. Creation refuses to overwrite an existing file.
`dbf_field` returns metadata valid until close. Check every status against
`DBF_OK`, including the return from `dbf_close`.

1. Load a record with `dbf_load(db, index)` or start an empty one with
   `dbf_blank(db)`. Both replace the current buffer.
2. `dbf_get` copies the field's fixed-width bytes and a NUL. Supply at least
   `width + 1` bytes. `dbf_put` accepts field text and adds space padding.
   Numeric text is right-aligned; callers provide its decimal point and
   fractional digits. Dates use YYYYMMDD and logical values use a single
   byte. Field values are raw text: no rounding, code-page conversion or
   calendar validation occurs. An empty value writes spaces.
3. `dbf_save(db, index)` updates that record. Saving at `dbf_count(db)`
   appends one. To delete or recall a loaded record, set its marker with
   `dbf_delete(db, 1)` or `dbf_delete(db, 0)` and save at the original index.
   Counts include deleted records. Closing discards unsaved buffer edits.

## File conventions and limits

Accepts version 03 tables, up to 128 fields, ten-byte field names and a
4,000-byte record including the deletion marker. A table can be
at most 8,388,607 bytes long, the limit of the Aztec run-time library. Logical length comes from the DBF header so CP/M
filesystem padding does not add records. Memo versions, unsupported field
types and tables flagged as encrypted, mid-transaction or indexed return `DBF_TYPE`. Standalone index
files are never maintained. Use one writer and exclusive access for updates.
Writes are in place; a disk error should be reported to the caller. The
library preserves the existing header date on update and leaves it unset on
creation.

## Tests

`make test` exercises both target binaries under emu2 and compares the
logical DBF bytes, including unchanged records on either side of an update
past 64 KiB. It also checks rejection of malformed and unsupported headers.

For the reference OS matrix, run `make dbftest.cmd` and then
`python3 testpce.py`. Add `--dosplus PATH` for a DOS Plus 1.2 boot image.
The harness mounts disposable disks, runs the test in the guest, ejects the
data disk, and checks the written bytes on the host.
