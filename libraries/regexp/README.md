# REGEXP

A small ed-style regular expression library for Aztec C 4.3. Compile a pattern
once and test multiple NUL-terminated strings. Matching operates on unsigned
8-bit values, including CP437 bytes, and is case-sensitive.

## Build and use

Run `make` here to build `regexp.lib`, the CP/M-86 example `redemo.cmd` and
the DOS 1 example `redemo.com`. Run `make test` to exercise both targets with
emu2. The root distribution includes the library, public header, CP/M example
and license in `libs.zip` and `libs-1.img`.

Include `regexp.h` and link the application object before `regexp.lib`.

```c
#include "regexp.h"

int main()
{
    if (re_comp("^DISK[0-9][0-9]*$"))
        return 1;
    return re_exec("DISK12") == 1 ? 0 : 1;
}
```

- `re_comp(pattern)` returns a null pointer on success or a library-owned
  diagnostic string on failure. A successful compile copies the pattern into
  an internal program. The caller can then release or modify its input.
- `re_comp("")` and `re_comp(NULL)` reuse the current pattern. Both report
  an error if none exists. A failed compile invalidates the previous pattern.
- `re_exec(text)` returns 1 for a match, 0 for no match, or -1 for a null
  input pointer or missing compiled pattern. A search starts at each byte
  unless anchored. The library holds one pattern and is non-reentrant.

## Pattern syntax

| Pattern | Meaning |
| --- | --- |
| `.` | One byte, including newline. NUL always terminates the input. |
| `^`, `$` | Start and end of the string when first and last, respectively. |
| `[abc]`, `[a-z]`, `[^a-z]` | A set, an inclusive ascending byte range, or its complement. A first `]` and a first or final `-` are literal. |
| `*` | Greedy zero-or-more repetitions of the previous literal, dot, class or backreference. At the start or immediately after a group delimiter it is literal. |
| `\(` … `\)` | Capture a substring. Up to nine groups, numbered by opening order. |
| `\1` … `\9` | Match the bytes of a previously closed capture. An empty capture consumes zero bytes. |
| `\x` | Quote a byte outside a class, apart from group delimiters and backreference digits. |

Inside a class, backslash is literal. The matcher supports concatenation.
Characters such as `+`, `?`, `|` and ordinary parentheses are literals.

## Footprint

The compiled program, including retry slots, must fit in 512 bytes. A literal
uses two bytes, a dot uses one, a class uses 33, and the final instruction uses
one. On the 16-bit target each starred atom adds six bytes. Matching uses an
iterative loop with no heap allocation or recursive calls. Several overlapping
greedy repetitions can still require many retries.

With Aztec C 4.3, `-Ospeed -squeeze`, the library file is 4,352 bytes.
A CP/M-86 probe calling both functions linked to a 5,008-byte CMD. The same
probe linked against two stub functions produced a 2,880-byte CMD. The linker
reported increases of 1,922 bytes of code, 214 bytes of initialized data and
550 bytes of uninitialized static storage, including alignment.

## Origin

Adapted from the Berkeley matcher in DiscoBSD libc. The CP/M port uses unsigned
byte maps for classes and reserves its backtracking storage while compiling.
The source and redistribution notices are included here. [Upstream revision](https://github.com/chettrick/discobsd/blob/2c841439f950d06f17a032046417b3d0c0de9169/lib/libc/gen/regex.c) · [License](LICENSE.md)
