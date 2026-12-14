/* Generated from parser.y by YACC.CMD. See make regen. */
# define CHAR 257
# define CCL 258
# define NCCL 259
# define STR 260
# define DELIM 261
# define SCON 262
# define ITER 263
# define NEWE 264
# define NULLS 265
# define CAT 266

# line 11 "PARSER.Y"
# include "ldefs.h"

int i;
int j,k;
int g;
uchar *p;

#define YYSTYPE union _yystype_
union _yystype_
{
    int i;
    uchar   *cp;
};
#define yyclearin yychar = -1
#define yyerrok yyerrflag = 0
extern int yychar;
extern short yyerrflag;
#ifndef YYMAXDEPTH
#define YYMAXDEPTH 150
#endif
#ifndef YYSTYPE
#define YYSTYPE int
#endif
YYSTYPE yylval, yyval;
# define YYERRCODE 256

# line 210 "PARSER.Y"

int
yylex(void)
{
    uchar *p;
    int c, i;
    uchar  *t, *xp;
    int n, j, k, x;
    static int sectbegin;
    static int shared;  /* A chain of | actions needs a following rule. */
    static uchar token[TOKENSIZE];
    static int iter;
    static int expansions;


    if(sect == DEFSECTION) {        /* definitions section */
        while(!eof) {
            if(prev == '\n'){       /* next char is at beginning of line */
                if (!getl(p=buf)) break;
                switch(*p){
                case '%':
                    switch(*(p+1)){
                    case '%':
                        lgate();
                        fprintf(fout,"#define YYNEWLINE %d\n",'\n');
                        fprintf(fout,"int\nyylex(void){\nint nstr; extern int yyprevious;\n");
                        sectbegin = TRUE;
                        name = myalloc(treesize,sizeof(*name));
                        left = myalloc(treesize,sizeof(*left));
                        right = myalloc(treesize,sizeof(*right));
                        nullstr = myalloc(treesize,sizeof(*nullstr));
                        parent = myalloc(treesize,sizeof(*parent));
                        ptr = myalloc(treesize,sizeof(*ptr));
                        if(name == 0 || left == 0 || right == 0 || parent == 0 || nullstr == 0 || ptr == 0)
                            error("Too little core for parse tree");
                        return DELIM;
                    case '{':
                        lgate();
                        while(getl(p) && strcmp((char*)p,"%}") != 0)
                            fprintf(fout, "%s\n",(char*)p);
                        if (!strcmp((char *)p, "%}")) continue;
                        error("Premature eof");
                    case 's': case 'S':     /* start conditions */
                        lgate();
                        while(*p && strchr(" \t,", *p) == 0) p++;
                        n = TRUE;
                        while(n){
                            while(*p && strchr(" \t,", *p)) p++;
                            t = p;
                            while(*p && strchr(" \t,", *p) == 0)p++;
                            if(!*p) n = FALSE;
                            *p++ = 0;
                            if (*t == 0) continue;
                            if (sptr >= STARTSIZE - 1 || strlen((char *)t) >= STARTCHAR - (sp - stchar))
                                error("Start conditions full");
                            i = sptr*2;
                            fprintf(fout,"#define %s %d\n",(char*)t,i);
                            strcpy((char*)sp, (char*)t);
                            sname[sptr++] = sp;
                            sname[sptr] = 0;    /* required by lookup */
                            if(sptr >= STARTSIZE)
                                error("Too many start conditions");
                            sp += strlen((char*)sp) + 1;
                            if(sp >= stchar+STARTCHAR)
                                error("Start conditions too long");
                        }
                        continue;
                    default:
                        error("Unsupported directive %s",p);
                        continue;
                    }   /* end of switch after seeing '%' */
                case ' ': case '\t':        /* must be code */
                    lgate();
                    fprintf(fout, "%s\n",(char*)p);
                    continue;
                default:        /* definition */
                    while(*p && !isspace(*p)) p++;
                    if(*p == 0)
                        continue;
                    prev = *p;
                    *p = 0;
                    bptr = p+1;
                    yylval.cp = buf;
                    if(isdigit(buf[0]))
                        warning("Substitution strings may not begin with digits");
                    return STR;
                }
            }
            /* still sect 1, but prev != '\n' */
            else {
                p = bptr;
                while(*p && isspace(*p)) p++;
                if(*p == 0)
                    warning("No translation given - null string assumed");
                strcpy((char*)token, (char*)p);
                yylval.cp = token;
                prev = '\n';
                return STR;
            }
        }
        /* end of section one processing */
    } else if(sect == RULESECTION){     /* rules and actions */
        while(!eof){
            switch(c=gch()){
            case '\0':
                goto end_rules;
            case '\n':
                if (prev == '\n') continue;
                goto discard;
            case ' ':
            case '\t':
                i = prev == '\n';
                while (lookahead == ' ' || lookahead == '\t') gch();
                if (lookahead == '\n') {
                    gch();
                    if (i) continue;
                discard:
                    shared = FALSE;
                    /* An omitted action consumes the match without echoing. */
                    if (!funcflag) phead2();
                    funcflag = TRUE;
                    fprintf(fout, "case %d: break;\n", casecount);
                    x = NEWE;
                    break;
                }
                if(sectbegin == TRUE){
                    cpyact();
                    while((c=gch()) && c != '\n');
                    continue;
                }
                if(!funcflag)phead2();
                funcflag = TRUE;
                fprintf(fout,"case %d:\n",casecount);
                shared = !cpyact();
                if (!shared)
                    fprintf(fout,"break;\n");
                while((c=gch()) && c != '\n');

                x = NEWE;
                break;
            case '%':
                if(prev != '\n') goto character;
                if(lookahead == '{'){   /* included code */
                    getl(buf);
                    while(!eof && getl(buf) && strcmp("%}",(char*)buf) != 0)
                        fprintf(fout,"%s\n",(char*)buf);
                    continue;
                }
                if(lookahead == '%'){
                    if (shared) error("Missing rule after shared action");
                    gch();
                    gch();
                    x = DELIM;
                    break;
                }
                goto character;
            case '|':
                if(lookahead == ' ' || lookahead == '\t' || lookahead == '\n'){
                    error("Use a shared action after whitespace");
                    continue;
                }
                x = '|';
                break;
            case '$':
                if(lookahead == '\n' || lookahead == ' ' || lookahead == '\t' || lookahead == '|' || lookahead == '/'){
                    x = c;
                    break;
                }
                goto character;
            case '^':
                if(prev != '\n' && scon != TRUE) goto character;    /* valid only at line begin */
                x = c;
                break;
            case '?':
            case '+':
            case '.':
            case '*':
            case '(':
            case ')':
            case ',':
            case '/':
                x = c;
                break;
            case '}':
                iter = FALSE;
                x = c;
                break;
            case '{':   /* either iteration or definition */
                c = gch();
                if (c >= '0' && c <= '9'){  /* iteration */
                    iter = TRUE;
                ieval:
                    i = 0;
                    while (c >= '0' && c <= '9'){
                        if (i >= TOKENSIZE - 1) error("Token too long");
                        token[i++] = c;
                        c = gch();
                    }
                    token[i] = 0;
                    if (i > 3 || atoi((char*)token) > TREESIZE) error("Iteration too large");
                    yylval.i = atoi((char*)token);
                    munputc(c);
                    x = ITER;
                    break;
                } else {        /* definition */
                    i = 0;
                    while(c && c!='}'){
                        if (i >= TOKENSIZE - 1) error("Token too long");
                        token[i++] = c;
                        c = gch();
                    }
                    token[i] = 0;
                    if (!c || ++expansions > TREESIZE) error("Bad or recursive definition");
                    i = lookup(token,def);
                    if(i < 0)
                        error("Definition %s not found",token);
                    else
                        munputs(subs[i]);
                    continue;
                }
            case '<':       /* start condition ? */
                if(prev != '\n')        /* not at line begin, not start */
                    goto character;
                t = slptr;
                do {
                    i = 0;
                    c = gch();
                    while(c != ',' && c && c != '>'){
                        if (i >= TOKENSIZE - 1) error("Token too long");
                        token[i++] = c;
                        c = gch();
                    }
                    token[i] = 0;
                    if(i == 0)
                        goto character;
                    i = lookup(token,sname);
                    if(i < 0) {
                        error("Undefined start condition %s",token);
                        continue;
                    }
                    if (slptr >= slist + STARTSIZE - 1) error("Too many start conditions");
                    *slptr++ = i+1;
                } while(c && c != '>');
                *slptr++ = 0;
                /* check if previous value re-usable */
                for (xp=slist; xp<t; ){
                    if (strcmp((char*)xp, (char*)t)==0)
                        break;
                    while (*xp++);
                }
                if (xp<t){
                    /* re-use previous pointer to string */
                    slptr=t;
                    t=xp;
                }
                if(slptr > slist+STARTSIZE)     /* note not packed ! */
                    error("Too many start conditions used");
                yylval.cp = t;
                x = SCON;
                break;
            case '"':
                i = 0;
                while((c=gch()) && c != '"' && c != '\n'){
                    if(c == '\\') c = usescape(gch());
                    if (i >= TOKENSIZE - 1) error("Token too long");
                    token[i++] = c;
                }
                if(!c || c == '\n') {
                    yyline--;
                    error("Non-terminated string");
                    yyline++;
                }
                token[i] = 0;
                if(i == 0)x = NULLS;
                else if(i == 1){
                    yylval.i = token[0];
                    x = CHAR;
                } else {
                    yylval.cp = token;
                    x = STR;
                }
                break;
            case '[':
                for(i=1;i<NCH;i++) symbol[i] = 0;
                x = CCL;
                if((c = gch()) == '^'){
                    x = NCCL;
                    c = gch();
                }
                while(c != ']' && c){
                    if(c == '\\') c = usescape(gch());
                    symbol[c] = 1;
                    j = c;
                    if((c=gch()) == '-' && lookahead != ']'){       /* range specified */
                        c = gch();
                        if(c == '\\') c = usescape(gch());
                        k = c;
                        if(j > k) {
                            n = j;
                            j = k;
                            k = n;
                        }
                        if(!(('A' <= j && k <= 'Z') ||
                             ('a' <= j && k <= 'z') ||
                             ('0' <= j && k <= '9')))
                            warning("Non-portable Character Class");
                        for(n=j+1;n<=k;n++)
                            symbol[n] = 1;      /* implementation dependent */
                        c = gch();
                    }
                }
                if (!c) error("Unterminated character class");
                /* try to pack ccl's */
                i = 0;
                for(j=0;j<NCH;j++)
                    if(symbol[j])token[i++] = j;
                token[i] = 0;
                p = ccptr;
                if(optim){
                    p = ccl;
                    while(p <ccptr && strcmp((char*)token,(char*)p) != 0)p++;
                }
                if(p < ccptr)   /* found it */
                    yylval.cp = p;
                else {
                    yylval.cp = ccptr;
                    if (i >= CCLSIZE - (ccptr - ccl)) error("Character classes full");
                    strcpy((char*)ccptr,(char*)token);
                    ccptr += strlen((char*)token) + 1;
                    if(ccptr >= ccl+CCLSIZE)
                        error("Too many large character classes");
                }
                cclinter(x==CCL);
                break;
            case '\\':
                c = usescape(gch());
            default:
            character:
                if(iter){   /* second part of an iteration */
                    iter = FALSE;
                    if('0' <= c && c <= '9')
                        goto ieval;
                }
                if(lookahead >= 0 && lookahead < 128 && isalpha(lookahead)){
                    i = 0;
                    yylval.cp = token;
                    if (i >= TOKENSIZE - 1) error("Token too long");
                    token[i++] = c;
                    while (lookahead >= 0 && lookahead < 128 && isalpha(lookahead)) {
                        if (i >= TOKENSIZE - 1) error("Token too long");
                        token[i++] = gch();
                    }
                    if(lookahead == '?' || lookahead == '*' || lookahead == '+')
                        munputc(token[--i]);
                    token[i] = 0;
                    if(i == 1){
                        yylval.i = token[0];
                        x = CHAR;
                    }
                    else x = STR;
                } else {
                    yylval.i = c;
                    x = CHAR;
                }
            }
            scon = FALSE;
            if(x == SCON)scon = TRUE;
            sectbegin = FALSE;
            return x;
        }
    }
end_rules:
    if (shared) error("Missing rule after shared action");
    /* section three */
    if (!funcflag) error("Missing rules or actions");
    ptail();
    while(getl(buf))
        fprintf(fout,"%s\n",(char*)buf);
    return 0;
}
/* end of yylex */
short yyexca[] ={
-1, 1,
	0, -1,
	-2, 0,
	};
# define YYNPROD 33
# define YYLAST 291
short yyact[]={

  34,  45,  35,  23,  21,  43,  27,  28,   4,  34,
  16,  32,  41,  21,  46,  27,  28,  10,  34,  16,
  32,   8,  21,   9,  27,  28,  25,  29,  16,   6,
   7,   3,  24,  34,  27,  28,  29,  21,  11,  27,
  28,   2,   5,  16,   1,  29,  21,   0,  27,  28,
   0,   0,  16,   0,   0,  29,  21,   0,  20,   0,
  29,   0,  16,   0,   0,  21,   0,  20,   0,  29,
   0,  16,   0,   0,  31,   0,  20,   0,   0,   0,
  12,   0,   0,  12,   0,   0,   0,   0,  30,   0,
   0,  20,   0,  42,  36,  37,  38,  30,   0,   0,
   0,   0,   0,   0,   0,  39,  30,  40,   0,   0,
  20,   0,   0,   0,   0,   0,   0,   0,   0,  20,
   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,   0,   0,   0,  44,
   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
   0,  14,  17,  18,  15,   0,  19,  33,   0,  22,
  14,  17,  18,  15,   0,  19,  33,  26,  22,  14,
  17,  18,  15,   0,   0,  33,   0,  22,   0,   0,
   0,   0,   0,   0,  14,  17,  18,  15,   0,   0,
  33,   0,  22,  14,  17,  18,  15,   0,   0,  33,
   0,  22,  13,  14,  17,  18,  15,   7,  19,   0,
   0,  22,  14,  17,  18,  15,   0,  19,   0,   0,
  22 };
short yypact[]={

-248,-1000,-1000,-231,-1000,  16,-257,-1000,  16,-1000,
-1000,-1000, -27,-262,-1000,-1000,-1000,-1000,-1000,  25,
  25,  25,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,
  25,  -8,  25, -32,-1000,-1000, -18,   6, -36,  -3,
 -18,-124,-1000,-1000,-111,-1000,-1000 };
short yypgo[]={

   0,  44,  41,  31,  38,  21,  23,  17,  74 };
short yyr1[]={

   0,   1,   2,   2,   2,   6,   6,   3,   3,   4,
   5,   5,   7,   7,   8,   8,   8,   8,   8,   8,
   8,   8,   8,   8,   8,   8,   8,   8,   8,   8,
   8,   8,   8 };
short yyr2[]={

   0,   1,   4,   3,   1,   1,   0,   3,   0,   1,
   2,   1,   2,   2,   1,   1,   1,   1,   1,   2,
   2,   2,   3,   2,   3,   5,   3,   4,   2,   2,
   2,   3,   1 };
short yychk[]={

-1000,  -1,  -2,  -3, 256,  -4, 260, 261,  -5,  -6,
  -7,  -4,  -8, 256, 257, 260,  46, 258, 259, 262,
  94,  40, 265, 260,  -6,  -7, 264,  42,  43,  63,
 124,  -8,  47, 263,  36, 264,  -8,  -8,  -8,  -8,
  -8,  44, 125,  41, 263, 125, 125 };
short yydef[]={

   8,  -2,   1,   0,   4,   6,   0,   9,   6,   3,
  11,   5,   0,   0,  14,  15,  16,  17,  18,   0,
   0,   0,  32,   7,   2,  10,  12,  19,  20,  21,
   0,  23,   0,   0,  30,  13,  28,  29,   0,  22,
  24,   0,  26,  31,   0,  27,  25 };
#if	!defined(lint) && defined(DOSCCS)
static char yaccpar_sccsid[] = "@(#)yaccpar	4.1	(Berkeley)	2/11/83";
#endif

#
# define YYFLAG -1000
# define YYERROR goto yyerrlab
# define YYACCEPT return(0)
# define YYABORT return(1)

/*	parser for yacc output	*/

#ifdef YYDEBUG
int yydebug = 0; /* 1 for debugging */
#endif
YYSTYPE yyv[YYMAXDEPTH]; /* where the values are stored */
int yychar = -1; /* current input token number */
int yynerrs = 0;  /* number of errors */
short yyerrflag = 0;  /* error recovery flag */

yyparse() {

	short yys[YYMAXDEPTH];
	short yyj, yym;
	register YYSTYPE *yypvt;
	register short yystate, *yyps, yyn;
	register YYSTYPE *yypv;
	register short *yyxi;

	yystate = 0;
	yychar = -1;
	yynerrs = 0;
	yyerrflag = 0;
	yyps= &yys[-1];
	yypv= &yyv[-1];

 yystack:    /* put a state and value onto the stack */

#ifdef YYDEBUG
	if( yydebug  ) printf( "state %d, char 0%o\n", yystate, yychar );
#endif
		if( ++yyps>= &yys[YYMAXDEPTH] ) { yyerror( "yacc stack overflow" ); return(1); }
		*yyps = yystate;
		++yypv;
		*yypv = yyval;

 yynewstate:

	yyn = yypact[yystate];

	if( yyn<= YYFLAG ) goto yydefault; /* simple state */

	if( yychar<0 ) if( (yychar=yylex())<0 ) yychar=0;
	if( (yyn += yychar)<0 || yyn >= YYLAST ) goto yydefault;

	if( yychk[ yyn=yyact[ yyn ] ] == yychar ){ /* valid shift */
		yychar = -1;
		yyval = yylval;
		yystate = yyn;
		if( yyerrflag > 0 ) --yyerrflag;
		goto yystack;
		}

 yydefault:
	/* default state action */

	if( (yyn=yydef[yystate]) == -2 ) {
		if( yychar<0 ) if( (yychar=yylex())<0 ) yychar = 0;
		/* look through exception table */

		for( yyxi=yyexca; (*yyxi!= (-1)) || (yyxi[1]!=yystate) ; yyxi += 2 ) ; /* VOID */

		while( *(yyxi+=2) >= 0 ){
			if( *yyxi == yychar ) break;
			}
		if( (yyn = yyxi[1]) < 0 ) return(0);   /* accept */
		}

	if( yyn == 0 ){ /* error */
		/* error ... attempt to resume parsing */

		switch( yyerrflag ){

		case 0:   /* brand new error */

			yyerror( "syntax error" );
		yyerrlab:
			++yynerrs;

		case 1:
		case 2: /* incompletely recovered error ... try again */

			yyerrflag = 3;

			/* find a state where "error" is a legal shift action */

			while ( yyps >= yys ) {
			   yyn = yypact[*yyps] + YYERRCODE;
			   if( yyn>= 0 && yyn < YYLAST && yychk[yyact[yyn]] == YYERRCODE ){
			      yystate = yyact[yyn];  /* simulate a shift of "error" */
			      goto yystack;
			      }
			   yyn = yypact[*yyps];

			   /* the current yyps has no shift onn "error", pop stack */

#ifdef YYDEBUG
			   if( yydebug ) printf( "error recovery pops state %d, uncovers %d\n", *yyps, yyps[-1] );
#endif
			   --yyps;
			   --yypv;
			   }

			/* there is no state on the stack with an error shift ... abort */

	yyabort:
			return(1);


		case 3:  /* no shift yet; clobber input char */

#ifdef YYDEBUG
			if( yydebug ) printf( "error recovery discards char %d\n", yychar );
#endif

			if( yychar == 0 ) goto yyabort; /* don't discard EOF, quit */
			yychar = -1;
			goto yynewstate;   /* try again in the same state */

			}

		}

	/* reduction by production yyn */

#ifdef YYDEBUG
		if( yydebug ) printf("reduce %d\n",yyn);
#endif
		yyps -= yyr2[yyn];
		yypvt = yypv;
		yypv -= yyr2[yyn];
		yyval = yypv[1];
		yym=yyn;
			/* consult goto table to find next state */
		yyn = yyr1[yyn];
		yyj = yypgo[yyn] + *yyps + 1;
		if( yyj>=YYLAST || yychk[ yystate = yyact[yyj] ] != -yyn ) yystate = yyact[yypgo[yyn]];
		switch(yym){

case 1:
# line 29 "PARSER.Y"
{
    } break;
case 3:
# line 34 "PARSER.Y"
{
        error("No rules");
    } break;
case 4:
# line 38 "PARSER.Y"
{
        } break;
case 7:
# line 43 "PARSER.Y"
{
        if (dptr >= DEFSIZE - 1) error("Too many definitions");
        if (strlen((char *)yypvt[-1].cp) + strlen((char *)yypvt[-0].cp) + 2 >
            DEFCHAR - (dp - dchar)) error("Definitions too long");
        strcpy((char*)dp,(char*)yypvt[-1].cp);
        def[dptr] = dp;
        dp += strlen((char*)yypvt[-1].cp) + 1;
        strcpy((char*)dp,(char*)yypvt[-0].cp);
        subs[dptr++] = dp;
        if(dptr >= DEFSIZE)
            error("Too many definitions");
        dp += strlen((char*)yypvt[-0].cp) + 1;
        if(dp >= dchar+DEFCHAR)
            error("Definitions too long");
        subs[dptr]=def[dptr]=0; /* for lookup - require ending null */
    } break;
case 9:
# line 62 "PARSER.Y"
{
        sect++;
        } break;
case 10:
# line 67 "PARSER.Y"
{   yyval.i = mn2(RNEWE,yypvt[-1].i,yypvt[-0].i);
        } break;
case 11:
# line 70 "PARSER.Y"
{   yyval.i = yypvt[-0].i;} break;
case 12:
# line 73 "PARSER.Y"
{
        if(divflg == TRUE)
            i = mn1(S1FINAL,casecount);
        else i = mn1(FINAL,casecount);
        yyval.i = mn2(RCAT,yypvt[-1].i,i);
        divflg = FALSE;
        if (++casecount > NACTIONS) error("Too many rules");
        } break;
case 13:
# line 82 "PARSER.Y"
{
        } break;
case 14:
# line 85 "PARSER.Y"
{   yyval.i = mn0(yypvt[-0].i); } break;
case 15:
# line 87 "PARSER.Y"
{
        p = yypvt[-0].cp;
        i = mn0(*p++);
        while(*p)
            i = mn2(RSTR,i,*p++);
        yyval.i = i;
        } break;
case 16:
# line 95 "PARSER.Y"
{   symbol['\n'] = 0;
        if(!psave){
            if (ccptr - ccl > CCLSIZE - NCH) error("Character classes full");
            p = ccptr;
            psave = ccptr;
            for(i=1;i<'\n';i++){
                symbol[i] = 1;
                *ccptr++ = i;
                }
            for(i='\n'+1;i<NCH;i++){
                symbol[i] = 1;
                *ccptr++ = i;
                }
            *ccptr++ = 0;
            if(ccptr > ccl+CCLSIZE)
                error("Too many large character classes");
            }
        else
            p = psave;
        yyval.i = mnp(RCCL, p);
        cclinter(1);
        } break;
case 17:
# line 118 "PARSER.Y"
{   yyval.i = mnp(RCCL,yypvt[-0].cp); } break;
case 18:
# line 120 "PARSER.Y"
{   yyval.i = mnp(RNCCL,yypvt[-0].cp); } break;
case 19:
# line 122 "PARSER.Y"
{   yyval.i = mn1(STAR,yypvt[-1].i); } break;
case 20:
# line 124 "PARSER.Y"
{   yyval.i = mn1(PLUS,yypvt[-1].i); } break;
case 21:
# line 126 "PARSER.Y"
{   yyval.i = mn1(QUEST,yypvt[-1].i); } break;
case 22:
# line 128 "PARSER.Y"
{   yyval.i = mn2(BAR,yypvt[-2].i,yypvt[-0].i); } break;
case 23:
# line 130 "PARSER.Y"
{   yyval.i = mn2(RCAT,yypvt[-1].i,yypvt[-0].i); } break;
case 24:
# line 132 "PARSER.Y"
{   if(!divflg){
            j = mn1(S2FINAL,-casecount);
            i = mn2(RCAT,yypvt[-2].i,j);
            yyval.i = mn2(DIV,i,yypvt[-0].i);
            }
        else {
            yyval.i = mn2(RCAT,yypvt[-2].i,yypvt[-0].i);
            warning("Extra slash removed");
            }
        divflg = TRUE;
        } break;
case 25:
# line 144 "PARSER.Y"
{   if(yypvt[-3].i > yypvt[-1].i){
            i = yypvt[-3].i;
            yypvt[-3].i = yypvt[-1].i;
            yypvt[-1].i = i;
            }
        if(yypvt[-1].i <= 0)
            error("Iteration range must be positive");
        else {
            j = yypvt[-4].i;
            for(k = 2; k<=yypvt[-3].i;k++)
                j = mn2(RCAT,j,dupl(yypvt[-4].i));
            /* Build positive alternatives first. A zero lower bound
             * makes the entire range optional, including before a suffix. */
            for(i = yypvt[-3].i ? yypvt[-3].i+1 : 2; i<=yypvt[-1].i; i++){
                g = dupl(yypvt[-4].i);
                for(k=2;k<=i;k++)
                    g = mn2(RCAT,g,dupl(yypvt[-4].i));
                j = mn2(BAR,j,g);
                }
            yyval.i = yypvt[-3].i ? j : mn1(QUEST, j);
            }
    } break;
case 26:
# line 167 "PARSER.Y"
{
        if(yypvt[-1].i < 0)warning("Can't have negative iteration");
        else if(yypvt[-1].i == 0) yyval.i = mn0(RNULLS);
        else {
            j = yypvt[-2].i;
            for(k=2;k<=yypvt[-1].i;k++)
                j = mn2(RCAT,j,dupl(yypvt[-2].i));
            yyval.i = j;
            }
        } break;
case 27:
# line 178 "PARSER.Y"
{
                /* from n to infinity */
        if(yypvt[-2].i < 0)warning("Can't have negative iteration");
        else if(yypvt[-2].i == 0) yyval.i = mn1(STAR,yypvt[-3].i);
        else if(yypvt[-2].i == 1)yyval.i = mn1(PLUS,yypvt[-3].i);
        else {      /* >= 2 iterations minimum */
            j = yypvt[-3].i;
            for(k=2;k<yypvt[-2].i;k++)
                j = mn2(RCAT,j,dupl(yypvt[-3].i));
            k = mn1(PLUS,dupl(yypvt[-3].i));
            yyval.i = mn2(RCAT,j,k);
            }
        } break;
case 28:
# line 192 "PARSER.Y"
{   yyval.i = mn2(RSCON,yypvt[-0].i,(uintptr)yypvt[-1].cp); } break;
case 29:
# line 194 "PARSER.Y"
{   yyval.i = mn1(CARAT,yypvt[-0].i); } break;
case 30:
# line 196 "PARSER.Y"
{   i = mn0('\n');
        if(!divflg){
            j = mn1(S2FINAL,-casecount);
            k = mn2(RCAT,yypvt[-1].i,j);
            yyval.i = mn2(DIV,k,i);
            }
        else yyval.i = mn2(RCAT,yypvt[-1].i,i);
        divflg = TRUE;
        } break;
case 31:
# line 206 "PARSER.Y"
{   yyval.i = yypvt[-1].i; } break;
case 32:
# line 208 "PARSER.Y"
{   yyval.i = mn0(RNULLS); } break;
		}
		goto yystack;  /* stack new state and value */

	}
