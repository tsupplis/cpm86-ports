%{
#include <stdio.h>
extern FILE *yyin;
int yylex(void);
int yyparse(void);
void yyerror(char *message);
static int result;
%}
%token INTEGER
%left '+' '-'
%left '*'
%%
start: expr            { result = $1; }
     ;
expr: INTEGER
    | expr '+' expr    { $$ = $1 + $3; }
    | expr '-' expr    { $$ = $1 - $3; }
    | expr '*' expr    { $$ = $1 * $3; }
    | '(' expr ')'     { $$ = $2; }
    ;
%%
/* The caller reports a single result for the whole expression. */
void yyerror(char *message)
{
}

int main(void)
{
    yyin = fopen("input.txt", "r");
    if (!yyin) {
        puts("Cannot open INPUT.TXT");
        return 1;
    }
    if (yyparse())
        puts("REJECT");
    else
        printf("RESULT %d\n", result);
    fclose(yyin);
    return 0;
}
