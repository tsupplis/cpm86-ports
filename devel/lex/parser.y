%token CHAR CCL NCCL STR DELIM SCON ITER NEWE NULLS
%left SCON '/' NEWE
%left '|'
%left '$' '^'
%left CHAR CCL NCCL '(' '.' STR NULLS
%left ITER
%left CAT
%left '*' '+' '?'

%{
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
%}

%%

acc :   lexinput
    {
    }
    ;
lexinput:   defns delim prods end
    |   defns delim end
    {
        error("No rules");
    }
    | error
    {
        }
    ;
end:        delim | ;
defns:  defns STR STR
    {
        if (dptr >= DEFSIZE - 1) error("Too many definitions");
        if (strlen((char *)$2.cp) + strlen((char *)$3.cp) + 2 >
            DEFCHAR - (dp - dchar)) error("Definitions too long");
        strcpy((char*)dp,(char*)$2.cp);
        def[dptr] = dp;
        dp += strlen((char*)$2.cp) + 1;
        strcpy((char*)dp,(char*)$3.cp);
        subs[dptr++] = dp;
        if(dptr >= DEFSIZE)
            error("Too many definitions");
        dp += strlen((char*)$3.cp) + 1;
        if(dp >= dchar+DEFCHAR)
            error("Definitions too long");
        subs[dptr]=def[dptr]=0; /* for lookup - require ending null */
    }
    |
    ;
delim:  DELIM
    {
        sect++;
        }
    ;
prods:  prods pr
    {   $$.i = mn2(RNEWE,$1.i,$2.i);
        }
    |   pr
    {   $$.i = $1.i;}
    ;
pr: r NEWE
    {
        if(divflg == TRUE)
            i = mn1(S1FINAL,casecount);
        else i = mn1(FINAL,casecount);
        $$.i = mn2(RCAT,$1.i,i);
        divflg = FALSE;
        if (++casecount > NACTIONS) error("Too many rules");
        }
    | error NEWE
    {
        }
r:  CHAR
    {   $$.i = mn0($1.i); }
    | STR
    {
        p = $1.cp;
        i = mn0(*p++);
        while(*p)
            i = mn2(RSTR,i,*p++);
        $$.i = i;
        }
    | '.'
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
        $$.i = mnp(RCCL, p);
        cclinter(1);
        }
    | CCL
    {   $$.i = mnp(RCCL,$1.cp); }
    | NCCL
    {   $$.i = mnp(RNCCL,$1.cp); }
    | r '*'
    {   $$.i = mn1(STAR,$1.i); }
    | r '+'
    {   $$.i = mn1(PLUS,$1.i); }
    | r '?'
    {   $$.i = mn1(QUEST,$1.i); }
    | r '|' r
    {   $$.i = mn2(BAR,$1.i,$3.i); }
    | r r %prec CAT
    {   $$.i = mn2(RCAT,$1.i,$2.i); }
    | r '/' r
    {   if(!divflg){
            j = mn1(S2FINAL,-casecount);
            i = mn2(RCAT,$1.i,j);
            $$.i = mn2(DIV,i,$3.i);
            }
        else {
            $$.i = mn2(RCAT,$1.i,$3.i);
            warning("Extra slash removed");
            }
        divflg = TRUE;
        }
    | r ITER ',' ITER '}'
    {   if($2.i > $4.i){
            i = $2.i;
            $2.i = $4.i;
            $4.i = i;
            }
        if($4.i <= 0)
            error("Iteration range must be positive");
        else {
            j = $1.i;
            for(k = 2; k<=$2.i;k++)
                j = mn2(RCAT,j,dupl($1.i));
            /* Build positive alternatives first. A zero lower bound
             * makes the entire range optional, including before a suffix. */
            for(i = $2.i ? $2.i+1 : 2; i<=$4.i; i++){
                g = dupl($1.i);
                for(k=2;k<=i;k++)
                    g = mn2(RCAT,g,dupl($1.i));
                j = mn2(BAR,j,g);
                }
            $$.i = $2.i ? j : mn1(QUEST, j);
            }
    }
    | r ITER '}'
    {
        if($2.i < 0)warning("Can't have negative iteration");
        else if($2.i == 0) $$.i = mn0(RNULLS);
        else {
            j = $1.i;
            for(k=2;k<=$2.i;k++)
                j = mn2(RCAT,j,dupl($1.i));
            $$.i = j;
            }
        }
    | r ITER ',' '}'
    {
                /* from n to infinity */
        if($2.i < 0)warning("Can't have negative iteration");
        else if($2.i == 0) $$.i = mn1(STAR,$1.i);
        else if($2.i == 1)$$.i = mn1(PLUS,$1.i);
        else {      /* >= 2 iterations minimum */
            j = $1.i;
            for(k=2;k<$2.i;k++)
                j = mn2(RCAT,j,dupl($1.i));
            k = mn1(PLUS,dupl($1.i));
            $$.i = mn2(RCAT,j,k);
            }
        }
    | SCON r
    {   $$.i = mn2(RSCON,$2.i,(uintptr)$1.cp); }
    | '^' r
    {   $$.i = mn1(CARAT,$2.i); }
    | r '$'
    {   i = mn0('\n');
        if(!divflg){
            j = mn1(S2FINAL,-casecount);
            k = mn2(RCAT,$1.i,j);
            $$.i = mn2(DIV,k,i);
            }
        else $$.i = mn2(RCAT,$1.i,i);
        divflg = TRUE;
        }
    | '(' r ')'
    {   $$.i = $2.i; }
    |   NULLS
    {   $$.i = mn0(RNULLS); }
    ;
%%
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
