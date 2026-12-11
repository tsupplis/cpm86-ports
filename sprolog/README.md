# Small Prolog for CP/M-86

This standalone Aztec C port starts from Henri de Feraudy's Small Prolog 2.0.
The upstream README describes the interpreter as public domain.
[Upstream source at revision 94222e8](https://github.com/a-yiorgos/smallprolog/tree/94222e8)

Run `make` to build `sprolog.cmd` with `aztec43_acc`. Run `make test` with
`emu2` on PATH. The interpreter links Aztec's math library in the small model.
The six arenas and two I/O buffers in prcpm.c share the data segment with
the C runtime. Their initial sizes are fixed for this port. SPROLOG.INF and
the optional clock predicate are currently unsupported.

Copy `sprolog.cmd`, `sprolog.ini` and `examples/exampl1.spr` to the same
drive and user area.
Start the interpreter with `SPROLOG EXAMPL1.SPR` and enter
`(composer_period beethoven X)`. Answer `y` and press Return at the first
`More ?` prompt to see the second solution. Answer `n` and press Return to
return to the query prompt. Enter `(quit)` to exit.

A bare `SPROLOG` starts the query prompt after loading `SPROLOG.INI`
and processing `QUERY.INI` if present. To load several clause files, enter
`SPROLOG ONE.SPR B:TWO.SPR`. The interpreter loads them from left to right
before executing the initial query. Uppercase filenames and drive prefixes
are supported.

The language uses parenthesized goals. See the [user manual](MANUAL.md)
and [public-domain notice](LICENSE.md).

## Verification and limits

The 27 regression cases exercise startup, command-line filenames, backtracking
and all 18 example files. Each example is loaded and queried. The make example
is incomplete upstream. Its file-type predicate fails, so it cannot decide
whether a target needs rebuilding.

Disk 4 includes the interpreter, startup library and `EXAMPL1.SPR`. In PCE,
the disk was tested on CP/M-86 1.1 and Concurrent DOS 4.1 by loading the
example from the command line, requesting both Beethoven solutions, leaving
the tracer with a single keystroke and returning to the operating system.

Across the 18 example queries and two database and binding checks, peak heap
use was 21,024 of 23,552 bytes. The permanent string and object arena used up
to 10,628 of 12,288 bytes. Larger programs can reach either limit independently.
