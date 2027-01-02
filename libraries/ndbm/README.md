# NDBM for CP/M-86

`ndbm.lib` is the Berkeley hashed key database library. A database `NAME` is two files,
`NAME.pag` with the records and `NAME.dir` with the directory of split pages. `keydb` is
a small command-line tool built on it: run it without arguments for its commands.

Include `ndbm.h` and link the program's objects before `ndbm.lib`. `make` builds the
library and `keydb` for CP/M-86 and DOS, and `make test` checks both under emu2.

## Limits

- A key and its value share one 1,024-byte page: together at most 1,017 bytes.
- `NAME.pag` ends below 8 MB. A page that overflows is split, and large records or keys
  with similar hashes reach that limit with few records. The store then fails.
- Pointers returned by `dbm_fetch`, `dbm_firstkey` and `dbm_nextkey` are valid until the
  next call on the same database.

## Errors

`dbm_store` and `dbm_delete` return a negative value on failure. A read, write or damaged
page also sets an error that makes every later call fail, until `dbm_clearerr`. Check
`dbm_error` after a lookup or a listing: both return a null pointer at an error too.
