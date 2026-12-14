/* Emit the declarations and action dispatch surrounding the user code. */
#include "ldefs.h"

void
phead1(void)
{
    fprintf(fout, "typedef unsigned char Uchar;\n");
    fprintf(fout, "# include <stdio.h>\n# include <stdlib.h>\n");
    fprintf(fout, "# define U(x) x\n");
    fprintf(fout, "# define NLSTATE yyprevious=YYNEWLINE\n");
    fprintf(fout, "# define BEGIN yybgin = yysvec + 1 +\n");
    fprintf(fout, "# define INITIAL 0\n");
    fprintf(fout, "# define YYLERR yysvec\n");
    fprintf(fout, "# define YYSTATE (yyestate-yysvec-1)\n");
    if (optim)
        fprintf(fout, "# define YYOPTIM 1\n");
    fprintf(fout, "# define YYLMAX 200\n");
    fprintf(fout,
            "void yyunput(int); int yyinput(void);\n#define unput(c) yyunput(c)\n#define input() yyinput()\n");
    fprintf(fout, "# define yymore() (yymorfg=1)\n");
    fprintf(fout, "# define ECHO fprintf(yyout, \"%%s\",yytext)\n");
    fprintf(fout, "int yyleng; extern char yytext[];\n");
    fprintf(fout, "int yymorfg;\n");
    fprintf(fout, "extern Uchar *yysptr, yysbuf[];\n");
    fprintf(fout, "\n");
    fprintf(fout, "FILE *yyin = {stdin}, *yyout = {stdout};\n");
    fprintf(fout, "extern int yylineno;\n");
    fprintf(fout, "struct yysvf {\n");
    fprintf(fout, "\tint yystoff;\n");
    fprintf(fout, "\tstruct yysvf *yyother;\n");
    fprintf(fout, "\tint *yystops;};\n");
    fprintf(fout, "struct yysvf *yyestate;\n");
    fprintf(fout, "extern struct yysvf yysvec[], *yybgin;\n");
    fprintf(fout, "void yyreset(void); int yylook(void), yywrap(void), yyback(int *, int);\n");
    fprintf(fout, "# define output(c) putc(c,yyout)\n");
}

void
phead2(void)
{
    fprintf(fout, "while((nstr = yylook()) >= 0){\n");
    fprintf(fout, "switch(nstr){\n");
    fprintf(fout, "case 0:\n");
    fprintf(fout, "if(yywrap()) return(0); yyreset(); break;\n");
}

void
ptail(void)
{
    if (!pflag) {
        fprintf(fout, "default:\n");
        fprintf(fout, "fprintf(yyout,\"bad switch yylook %%d\",nstr);\n");
        fprintf(fout, "}} return(0); }\n");
        fprintf(fout, "/* end of yylex */\n");
    }
    pflag = 1;
}

void
statistics(void)
{
    fprintf(errorf, "%d/%d nodes(%%e), %d/%d positions(%%p), %d/%d states(%%n),\n",
            tptr, treesize, (int)(nxtpos - positions), maxpos, stnum + 1, nstates);
    fprintf(errorf, "%ld transitions, %d/%d packed char classes(%%k),\n",
            rcount, (int)(pcptr - pchar), pchlen);
    if (optim)
        fprintf(errorf, "%d/%d packed transitions(%%a), ", nptr, ntrans);
    fprintf(errorf, "%d/%d output slots(%%o)", yytop, outsize);
    fprintf(errorf, "\n");
}
