# SQ, USQ, SQTYPE

Squeeze, unsqueeze and display squeezed (`.?Q?`) files, compatible with the CP/M programs
of the same names.

```
sq [-] file ...         squeeze FILE.TXT to FILE.TQT; - writes one file to the console output
usq [-nu] file ...      unsqueeze to the original name
                        -n  remove carriage returns
                        -u  keep upper-case names
sqtype file ...         display squeezed or plain text files
```

USQ creates files in the current directory of the current drive. It refuses an original
name that has wildcards or is the squeezed file's own name.

## Sources

`xsq.c` is SQ, `xusq.c` USQ and `xtype.c` SQTYPE. USQ and SQTYPE share the decoder in
`unsq.c` and `getuhuff.asm`.

## AUTHOR


```
        Richard Greenlaw
        251 Colony Ct.
        Gahanna, OH  43230
```


## BUGS

Malformed archive filenames and decoding trees, and truncated archives, are
rejected with an error.
Unsqueezing stops cleanly if the destination cannot be created.
SQ and USQ report output write, flush and close failures and return a failure
status instead of reporting success. An incomplete output may remain after
an I/O failure; do not use it as a valid archive or restored file.

Run `make test` to check binary round trips, malformed archives, filename
boundaries, decoding-tree depth and recovery to the next input file. Target
stdio fault-injection tests also cover write, flush and close errors.
