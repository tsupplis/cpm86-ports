#include <stdio.h>
#include <string.h>
#include "regexp.h"

static int failed;
static char pat[514];

static void check(ok, label)
int ok;
const char *label;
{
    if (!ok) {
        printf("FAIL: %s\n", label);
        ++failed;
    }
}

static void matches(pattern, text, expected)
const char *pattern, *text;
int expected;
{
    check(re_comp(pattern) == 0 && re_exec(text) == expected, pattern);
}

static void invalid(pattern)
const char *pattern;
{
    check(re_comp(pattern) != 0 && re_exec("") == -1, "invalid expression");
}

int main()
{
    int i;
    char one[2], two[3], literal[3];
    static char all[] = "^[x-y]$";
    static char neg[] = "^[^x-y]$";
    static char high[] = "^\\([x-y]\\)\\1$";

    check(re_exec("a") == -1 && re_comp("") != 0, "no initial expression");
    matches("^$", "", 1);
    matches("^$", "a", 0);
    matches(".*Z$", "first\nlastZ", 1);
    matches(".*Z$", "Zlast", 0);
    matches(".*$", "", 1);
    matches(".*\\(a*\\)b\\1$", "prefixaabaa", 1);
    matches("a*Z$", "prefixZ", 1);  /* Other starred atoms still need a search. */
    matches("a.$", "ba\n", 1);
    matches("a.$", "a", 0);
    matches("ab*", "A", 0);
    matches("^[^0-9]*$", "ABC", 1);
    matches("^[^0-9]*$", "A0C", 0);
    matches("^[]-]*$", "]-]", 1);
    matches("^\\*\\.$", "*.", 1);
    matches("^a*ab$", "aaaab", 1);
    matches("^a*a*ab$", "aab", 1);
    matches("^a*a*ab$", "aaac", 0);
    matches("^\\(a*\\)a\\1$", "aaaaa", 1);
    matches("^\\(a*\\)a\\1$", "aaaa", 0);
    matches("^\\(ab\\)\\1*abc$", "abababc", 1);
    matches("^\\(ab\\)\\1*abc$", "ababcx", 0);
    matches("^\\(\\)\\1*$", "", 1);
    matches("^\\(\\)\\1*$", "z", 0);
    matches("^\\(a\\(b\\)\\)\\2\\1$", "abbab", 1);
    matches("^\\(a\\)\\(b\\)\\(c\\)\\(d\\)\\(e\\)\\(f\\)\\(g\\)\\(h\\)\\(i\\)\\9$",
            "abcdefghii", 1);
    matches("b$", "ab", 1);
    check(re_comp("") == 0 && re_exec("cc") == 0, "reuse after no match");
    check(re_comp((char *)0) == 0 && re_exec("bb") == 1, "null reuse");
    invalid("[abc"); invalid("[a-"); invalid("[z-a]"); invalid("\\");
    invalid("\\("); invalid("\\)"); invalid("\\1"); invalid("\\(\\1\\)");
    invalid("\\(\\(\\(\\(\\(\\(\\(\\(\\(\\(");
    check(re_comp("") != 0, "failed compile invalidates previous pattern");

    /* Enumerate every non-NUL byte, including ASCII metacharacters. */
    one[1] = two[2] = literal[2] = 0;
    all[2] = 1; all[4] = (char)255;
    neg[3] = 127; neg[5] = (char)254;
    high[4] = (char)128; high[6] = (char)255;
    for (i = 1; i <= 255; ++i) {
        one[0] = two[0] = two[1] = literal[1] = (char)i;
        literal[0] = '\\';
        if (strchr("()123456789", i))
            matches(one, one, 1);
        else
            matches(literal, one, 1);
        matches(all, one, 1);
        matches(neg, one, i < 127 || i == 255);
        matches(high, two, i >= 128);
    }
    matches("^.$", "\200", 1);
    matches("^.$", "\377", 1);
    matches("^.$", "", 0);
    matches("^a$", "a\0b", 1);
    /* 511 one-byte DOT instructions and END fill exactly 512 bytes. */
    memset(pat, '.', 511);
    pat[511] = 0;
    check(re_comp(pat) == 0 && re_exec(pat) == 1, "exact compiled limit");
    pat[511] = '.'; pat[512] = 0;
    invalid(pat);
    pat[510] = 'a'; pat[511] = 0;
    invalid(pat);
    pat[509] = '['; pat[510] = 'a'; pat[511] = ']'; pat[512] = 0;
    invalid(pat);
    pat[509] = '*'; pat[510] = 0;
    invalid(pat);
    matches("^ok$", "ok", 1);
    if (!failed) puts("REGEXP tests passed");
    return failed != 0;
}
