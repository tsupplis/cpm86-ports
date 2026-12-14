%{
#include "ytab.h"
extern int yylval;
%}
%%
[0-9]+    { yylval = atoi(yytext); return INTEGER; }
[ \t\n]+  ;
.         { return (unsigned char)yytext[0]; }
%%
int yywrap(void)
{
    return 1;
}
