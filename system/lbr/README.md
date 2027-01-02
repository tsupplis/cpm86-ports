# LBR tools

Programs for `.LBR` libraries, the CP/M archive format of LU by Gary P. Novosielski.

| Program | Use |
| --- | --- |
| LU86 | Create, list, extract, print, delete from and reorganize a library |
| DELBR | Extract every member of a library |
| LBRDIR | List a library's directory |
| LBRTYPE | Show one text member, squeezed or not |

```
lu86 un32 mylib *.txt    create MYLIB.LBR with 32 slots and add files
lu86 u mylib notes.txt   add or replace a member
lu86 tv mylib            list, with positions and sizes in records
lu86 e mylib *.doc       extract
lu86 d mylib old.txt     delete
lu86 r mylib             reorganize: reclaim the space of deleted members
delbr mylib
lbrtype mylib notes.txt
```

Run LU86 without arguments for all its options.

## Limits

- LU86 handles at most 255 members. DELBR has no limit below 4095.
- A library holds at most 65535 records of 128 bytes, just under 8 MB.
- Members are whole records: a file comes back padded to 128 bytes.
- LU86 never adds a library to itself. LU86 and DELBR skip members whose name has
  wildcards or is the library's own.

## Tests

`make test` runs the programs under emu2 on libraries built by the tests, with injected
close and rename failures.
