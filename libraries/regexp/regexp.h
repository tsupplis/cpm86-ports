#ifndef REGEXP_H
#define REGEXP_H

/* One active pattern. A compile error invalidates it. A null or empty
 * pattern reuses it. The returned diagnostic belongs to the library. */
#ifdef __STDC__
const char *re_comp(const char *pattern);
int re_exec(const char *text);
#else
const char *re_comp();
int re_exec();
#endif

#endif
