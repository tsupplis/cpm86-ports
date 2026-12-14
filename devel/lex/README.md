# Lex for CP/M-86

LEX.CMD generates an 8-bit C scanner from a classic Lex specification.
It runs on its own. The scanner template travels in the CMD EXTRA group.
Generated programs need only the Aztec C runtime and your application code.

## Command line

```text
LEX [-TVNF] [drive:]name[.ext]
LEX -V B:CALC.L
LEX -nf calc
```

Switches and file names accept either case, including mixed or combined
switches. CP/M command-tail capitalization leaves patterns, identifiers,
strings and actions inside the specification unchanged. Supply one file on
drive A through P. Use letters, digits, underscore or hyphen in each 8.3
component. The default extension is .L.

| Option | Effect |
| --- | --- |
| -V | Print generator table usage |
| -N | Suppress statistics (default). The last V or N wins |
| -F | Disable transition compression. Large scanners can exceed the tables sooner |
| -T | Write C to standard output, with diagnostics on standard error |

Normally Lex creates LEXYY.C on the current drive. Leave LEXYY.TMP and
LEXYY.BAK free. A failed parse discards the temporary file and preserves
the previous output. After an interrupted replacement, check LEXYY.BAK
for the previous source before removing any files. Standard output can
contain partial C on error.

## Calculator with Yacc

Use YACC.CMD from devel-1 and LEX.CMD, CALC.L and CALC.Y from devel-2.
Copy them to a writable working disk. Run these CP/M commands there.

```text
YACC -D CALC.Y
LEX -V CALC.L
```

Yacc writes YTAB.C and YTAB.H. The scanner includes YTAB.H, returns
INTEGER and sets yylval. Transfer all three generated files to the
Aztec cross-build directory and link them together.

```sh
aztec43_acc -target=cpm86 -I. -Osize -squeeze -o calc.cmd ytab.c lexyy.c
```

Run CALC.CMD with INPUT.TXT containing one expression such as
`2+3*4`. Expect `RESULT 14`. Parentheses, addition, subtraction and
multiplication use target int arithmetic. Keep intermediate values within
the signed 16-bit range. Invalid syntax prints REJECT.

## Writing a scanner

Definitions and optional C declarations between `%{` and `%}` precede
the first `%%`. Start patterns in column one and separate the C action
with spaces or tabs. Use braces for multiple statements. A second `%%`
introduces ordinary C functions. For example, this standalone scanner
prints one word per line.

```lex
WORD [A-Za-z]+
%%
{WORD}  { puts(yytext); }
.       ;
\n      ;
%%
int yywrap(void) { return 1; }
int main(void) { return yylex(); }
```

- The longest match wins. Earlier rules break ties. Unmatched bytes echo
  to yyout. Use an explicit semicolon to discard a match.
- Use character classes, quoted literals, grouping, alternation, repetition,
  line anchors, trailing context and inclusive start conditions (`%s`,
  `<NAME>`, `BEGIN NAME;`). Use nonempty matches.
- Classic Lex concatenation binds more tightly than counted repetition.
  `xy{2}` matches `xyxy`. Use `x(y{2})` for `xyy`. A zero lower bound
  allows the repeated part to be absent, so `a{0,2}b` matches `b`, `ab` or `aab`.
- A vertical bar as the entire action shares the next rule's action.
  The last rule cannot end with a shared-action marker.
- yylex returns when an action returns a token or when yywrap returns 1
  at EOF (token zero). To continue, set yyin to the next file in yywrap
  and return 0. Supply your own yywrap and entry point.
- yyin and yyout default to stdin and stdout. yytext is NUL-terminated
  and valid until the next scan. yyleng counts matched bytes. yylineno
  starts at 1. Actions can use ECHO, input(), unput(c) and yymore().
- Text input skips CR, accepts LF and CRLF, and stops at Ctrl-Z, NUL or
  physical EOF. Bytes 128–255 remain distinct. Binary data, flex directives,
  REJECT, yyless and reentrant scanners are outside this dialect.

## Limits and maintenance

The SMALL profile allows 99 rules, 650 tree nodes, 300 states, 1,500
positions, 1,500 transition entries and 1,500 output slots. Different
expressions consume these at different rates. Use -V to inspect usage.
Definition and copied source lines fit 519 bytes. Generated scanners
allow 199 bytes per match including lookahead and yymore prefixes,
and 200 bytes of pushback. Overflow stops the scanner with a diagnostic.

Run `make` with aztec43_acc, pcdev_cmdmod and Python 3. The normal build
uses the checked-in parser.c. Run `make test` with emu2 for native
generation, compilation, scanning and error checks. To test the calculator
and verify the bootstrap, pass `make test YACC_CMD=path/to/yacc.cmd`.
After editing parser.y, use `make regen YACC_CMD=path/to/yacc.cmd`.
Regeneration normalizes CP/M text and corrects the classic skeleton's
one-past-end stack check in the local generated parser.

The generator derives from DiscoBSD usr.bin/lex (2c84143). See
[LICENSE.md](LICENSE.md) for the Plan 9 Foundation MIT notice and
RetroBSD terms. Keep the notice embedded in generated scanner source.
