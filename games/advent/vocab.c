/*
 * Re-coding of advent in C: data structure routines
 */
#include "hdr.h"
#include <string.h>

void
dstroy(object)
int object;
{       move(object,0);
}

void
juggle(object)
int object;
{       register int i,j;
	i=place[object];
	j=fixed[object];
	move(object,i);
	move(object+100,j);
}

void
move(object, where)
int object, where;
{       register int from;
	if (object<=100)
		from=place[object];
	else
		from=fixed[object-100];
	if (from>0 && from<=300) carry(object,from);
	drop(object,where);
}

int
put(object, where, pval)
int object, where, pval;
{       move(object,where);
	return(-1-pval);
}

void
carry(object, where)
int object, where;
{       register int temp;
	if (object<=100)
	{       if (place[object]== -1) return;
		place[object] = -1;
		holdng++;
	}
	if (atloc[where]==object)
	{       atloc[where]=plink[object];
		return;
	}
	for (temp=atloc[where]; plink[temp]!=object; temp=plink[temp]);
	plink[temp]=plink[object];
}

void
drop(object, where)
int object, where;
{	if (object>100) fixed[object-100]=where;
	else
	{       if (place[object]== -1) holdng--;
		place[object]=where;
	}
	if (where<=0) return;
	plink[object]=atloc[where];
	atloc[where]=object;
}

/*
 * Good hash function.
 * (C) 2006 Serge Vakulenko
 */
unsigned int rot13_hash (char *str)
{
        unsigned int len, hash, c;

        /* Max 5 utf8 characters. */
        len = 5;
        for (hash = 0; len > 0; str++) {
                c = (unsigned char) *str;
                if (c == 0)
                        break;
                if (! (c & 0x80))
                        len--;
                hash += (unsigned char) *str;
                /* The saved Aztec table uses a 16-bit accumulator. Widen
                 * the right shift so a shift by 19 is defined there. */
                hash -= (hash << 13) | ((unsigned long)hash >> 19);
        }
        return hash;
}

/* Saves retain the hash and meaning but omit the original word. Consult
 * section 4 of the build's ADVENT.MSG when two meanings share a hash. */
static const struct {
        char word[6];
        int meaning;
} spellings[] = {
#include "words.inc"
};

static int
has_spelling(char *word, int meaning)
{
        unsigned int i;

        for (i = 0; i < sizeof spellings / sizeof spellings[0]; i++)
                if (spellings[i].meaning == meaning &&
                    strncmp(word, spellings[i].word, 5) == 0)
                        return TRUE;
        return FALSE;
}

int
vocab(word, type, value)
char *word;
int type;       /* -2 stores, -1 accepts any word, >=0 selects a word class */
int value;
{
        unsigned int key = rot13_hash(word);
        int slot = key % HTSIZE;
        int first = -1;
        int count;
        struct hashtab *entry;

        for (count = 0; count < HTSIZE; count++) {
                entry = &voc[slot];
                if (entry->val == 0) {
                        if (type == -2) {
                                entry->hash = key;
                                entry->val = value;
                                return 0;
                        }
                        break;
                }
                if (type != -2 && (unsigned int)entry->hash == key &&
                    (type == -1 || entry->val / 1000 == type)) {
                        if (first < 0)
                                first = entry->val;
                        else if (first != entry->val) {
                                /* Retain the first meaning of a true homonym. */
                                if (has_spelling(word, first))
                                        break;
                                if (has_spelling(word, entry->val)) {
                                        first = entry->val;
                                        break;
                                }
                        }
                }
                if (++slot == HTSIZE)
                        slot = 0;
        }
        if (type == -1)
                return first;
        if (first >= 0)
                return first % 1000;
        if (type == -2)
                printf("Hash table overflow\n");
        else
                printf("Unable to find %s in vocab\n", word);
        exit(0);
        return -1;
}

void
copystr(w1, w2)                         /* copy one string to another   */
char *w1, *w2;
{       register char *s,*t;
	for (s=w1,t=w2; *s;)
		*t++ = *s++;
	*t=0;
}

int
weq(w1, w2)                             /* compare words                */
char *w1, *w2;                          /* w1 is user, w2 is system     */
{       register char *s,*t;
	register int i;
	s=w1;
	t=w2;
	for (i=0; i<5; i++)             /* compare at most 5 chars      */
	{       if (*t==0 && *s==0)
			return(TRUE);
		if (*s++ != *t++) return(FALSE);
	}
	return(TRUE);
}

int
length(str)                             /* includes 0 at end            */
char *str;
{       register char *s;
	register int n;
	for (n=0,s=str; *s++;) n++;
	return(n+1);
}

#if 0
void
prht()                                  /* print hash table             */
{       register int i,j,l;
	char *c;
	struct hashtab *h;
	for (i=0; i<HTSIZE/10+1; i++)
	{       printf("%4d",i*10);
		for (j=0; j<10; j++)
		{       if (i*10+j>=HTSIZE) break;
			h= &voc[i*10+j];
			putchar(' ');
			if (h->val==0)
			{       printf("-----");
				continue;
			}
			for (l=0, c=h->atab; l<5; l++)
				if ((*c ^ '=')) putchar(*c++ ^ '=');
				else putchar(' ');
		}
		putchar('\n');
	}
}
#endif
