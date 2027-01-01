/* Generated from gram.y by YACC.CMD. See make regen. */
# define FIRSTTOKEN 257
# define FINAL 258
# define FATAL 259
# define LT 260
# define LE 261
# define GT 262
# define GE 263
# define EQ 264
# define NE 265
# define MATCH 266
# define NOTMATCH 267
# define APPEND 268
# define ADD 269
# define MINUS 270
# define MULT 271
# define DIVIDE 272
# define MOD 273
# define UMINUS 274
# define ASSIGN 275
# define ADDEQ 276
# define SUBEQ 277
# define MULTEQ 278
# define DIVEQ 279
# define MODEQ 280
# define JUMP 281
# define XBEGIN 282
# define XEND 283
# define NL 284
# define PRINT 285
# define PRINTF 286
# define SPRINTF 287
# define SPLIT 288
# define IF 289
# define ELSE 290
# define WHILE 291
# define FOR 292
# define IN 293
# define NEXT 294
# define EXIT 295
# define BREAK 296
# define CONTINUE 297
# define PROGRAM 298
# define PASTAT 299
# define PASTAT2 300
# define ASGNOP 301
# define BOR 302
# define AND 303
# define NOT 304
# define NUMBER 305
# define VAR 306
# define ARRAY 307
# define FNCN 308
# define SUBSTR 309
# define LSUBSTR 310
# define INDEX 311
# define GETLINE 312
# define RELOP 313
# define MATCHOP 314
# define OR 315
# define STRING 316
# define DOT 317
# define CCL 318
# define NCCL 319
# define CHAR 320
# define CAT 321
# define STAR 322
# define PLUS 323
# define QUEST 324
# define POSTINCR 325
# define PREINCR 326
# define POSTDECR 327
# define PREDECR 328
# define INCR 329
# define DECR 330
# define FIELD 331
# define INDIRECT 332
# define LASTTOKEN 333

# line 36 "GRAM.Y"
#include "awk.h"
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

# line 267 "GRAM.Y"

short yyexca[] ={
-1, 1,
	0, -1,
	-2, 0,
	};
# define YYNPROD 121
# define YYLAST 1725
short yyact[]={

  55,  33,  35,  30,  69,  29,  67,  68, 159, 160,
 161, 176,  34, 224, 192, 200, 227, 199, 200, 155,
  45,  46, 208,  48,  46, 172, 114,  37,  38,  82,
 115, 196,  67,  68,  40,   6,   3,  43, 182,  55,
 181, 175,  30, 158,  29,  41,  15,  44,  55,   7,
  82,  30,  73,  29,  71, 209,  17, 180,  13, 132,
  57,  15,   4,  14, 215,  66, 235, 214, 233,  39,
  64,  62, 201,  63, 229,  65, 166,  59,  14, 132,
 122, 120,  49,  94, 113, 211,  15,  15,  66,  15,
 220, 119, 152,  64, 108, 151,  55, 150,  65,  30,
  77,  29,  47,  14,  14,  76,  14,  75,  11,  70,
 116,  89,  88,  50, 102,   9,  87, 105,  36, 171,
  16,   8,   5,   2,   1,   0,   0, 134,  60,  61,
   0,  94, 139, 174,   0,  86, 142, 143, 145, 146,
  56,   0,   0,   0,  55,   0,   0,  30,   0,  29,
 148, 149,   0,   0, 103, 104,   0, 106,   0, 162,
   0,   0,   0,   0, 147,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,   0,   0,   0,  94,
   0, 154,   0,   0,   0,   0,   0,   0,   0,   0,
 173, 177,  55,   0,   0,  30,   0,  29,  45,  46,
   0, 189,   0,   0,   0,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,  98,   0,   0,   0,
   0,   0, 202,  19, 203, 188,  30,  94,  29, 153,
  17, 210,   0,   0,   0,   0,   0,   0,   0,   0,
   0, 205,   0, 195,   0,  95,  96,  25,  27,  99,
   0, 100, 101,   0,  90,  91,  92,  93,  55, 199,
 200,  30,  42,  29,  98,  33,  35,   0,  24,  26,
   0,  28,  23,   0, 114,  94,  34, 107, 115, 190,
   0,  45,  46, 199, 200,   0,  25,  27, 186,  31,
  32,  37,  38,  95,  96,  25,  27,  99,   0, 100,
 101,   0,  90,  91,  92,  93,  12, 110, 111, 112,
 109,   0,  98,  33,  35,  34,  24,  26,   0,  28,
  23,   0,  55,   0,  34,  30,   0,  29,  31,  32,
  37,  38, 113, 199, 200,   0,   0,  31,  32,  37,
  38,  95,  96,  25,  27,  99,   0, 100, 101,   0,
  90,  91,  92,  93,   0,   0,   0,   0,   0, 228,
  98,  33,  35, 232,  24,  26,   0,  28,  23,   0,
  55,   0,  34,  30,   0,  29,   0,   0,   0,   0,
   0,   0,   0,   0,   0,  31,  32,  37,  38,  95,
  96,  25,  27,  99,   0, 100, 101,   0,  90,  91,
  92,  93,   0,   0,   0,  94,   0,  84,  98,  33,
  35,   0,  24,  26,   0,  28,  23,   0,  55, 121,
  34,  30,   0,  29,   0,   0,   0,   0,   0,   0,
   0,   0,   0,  31,  32,  37,  38,  95,  96,  25,
  27,  99,   0, 100, 101, 219,  90,  91,  92,  93,
   0,  55, 221,  94,  30,   0,  29,  33,  35,   0,
  24,  26,   0,  28,  23,   0,  10,   0,  34,   0,
  25,  27,   0, 234,  98,   0,   0, 236,   0, 238,
   0,  31,  32,  37,  38,   0,   0,  20,  33,  35,
   0,  24,  26,   0,  28,  23,   0, 183,   0,  34,
  30,   0,  29,  95,  96,  25,  27,   0,   0,   0,
   0,   0,  31,  32,  37,  38, 223,   0,   0,   0,
   0,  85,   0,  33,  35,   0,  24,  26,   0,  28,
  23,   0,  55, 213,  34,  30, 212,  29,  98,   0,
   0,   0,   0,   0,   0,   0,   0,  31,  32,  37,
  38,   0,   0, 157, 178, 110, 111, 112, 109,   0,
 159, 160, 161,   0,   0,   0,   0,  95,  96,  25,
  27,  99,   0, 100, 101,   0,  90,  91,  92,  93,
  55,   0,   0,  30,   0,  29,  98,  33,  35,   0,
  24,  26,  55,  28,  23,  30,   0,  29,  34,   0,
   0,   0,   0,   0,   0,   0,   0,   0,   0, 140,
 141,  31,  32,  37,  38,  95,  96,  25,  27,  99,
   0, 100, 101,   0,  90,  91,  92,  93,   0,  55,
   0,   0,  30,   0,  29,  33,  35,   0,  24,  26,
   0,  28,  23,   0,   0, 170,  34,   0,  43,   0,
   0,   0,   0,   0,   0,   0,   0,   0,   0,  31,
  32,  37,  38,   0,   0,  25,  27,  98,  55, 121,
   0,  30, 131,  29,   0,   0,   0,   0,   0,   0,
   0,   0,   0,  33,  35,   0,  24,  26,   0,  28,
  23,  53,  51, 194,  34,   0,  95,  96,  25,  27,
   0,   0,   0,   0,   0,   0, 185,  31,  32,  37,
  38,   0,   0,   0,   0,   0,  33, 187,   0,  24,
  26,  19,  28,  23,  30,   0,  29,  34,  17,   0,
  55, 231,   0,  30,   0,  29,   0,   0, 206, 207,
  31,  32,  37,  38,  25,  27,   0,   0,   0,   0,
   0,   0,   0,   0, 217, 218, 237,   0, 239,   0,
 240, 184,  33,  35, 222,  24,  26,   0,  28,  23,
   0,   0,   0,  34,   0,   0,   0,   0, 183,  25,
  27,  30,   0,  29,   0,   0,  31,  32,  37,  38,
  55, 230,   0,  30,   0,  29,   0,  33,  35,   0,
  24,  26,   0,  28,  23,   0,   0,   0,  34,   0,
   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
   0,  31,  32,  37,  38,   0,   0,  25,  27,  55,
 216,   0,  30,   0,  29,   0,   0,   0,  55,  25,
  27,  30, 169,  29,   0,  33,  35,   0,  24,  26,
   0,  28,  23,  53,  51,   0,  34,  33,  35,   0,
  24,  26,   0,  28,  23,   0,   0,   0,  34,  31,
  32,  37,  38,  42,   0,  55,  25,  27,  30, 168,
  29,  31,  32,  37,  38,   0,   0,  55,   0,   0,
  30, 167,  29,   0,  33,  35,   0,  24,  26,   0,
  28,  23,   0,   0,   0,  34,   0,   0,   0,   0,
   0,   0,   0,   0,   0,  25,  27,   0,  31,  32,
  37,  38,  55, 163,   0,  30,   0,  29,   0,   0,
   0,   0,   0,  33,  35,   0,  24,  26,   0,  28,
  23,   0,   0,   0,  34,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,   0,  31,  32,  37,
  38,  55, 121,   0,  30,   0,  29,   0,  25,  27,
  55,   0,   0,  30, 131,  29,   0,  25,  27,   0,
   0,   0,   0,   0,   0,  20,  33,  35,   0,  24,
  26,   0,  28,  23,   0,  33,  35,  34,  24,  26,
   0,  28,  23,   0,   0,   0,  34,   0,   0,   0,
  31,  32,  37,  38,   0,   0,   0,   0,   0,  31,
  32,  37,  38,   0,   0,  25,  27,  55, 129,   0,
  30,   0,  29,   0,   0,   0,  55,  25,  27,  30,
   0,  29, 184,  33,  35,   0,  24,  26,   0,  28,
  23,   0,   0, 114,  34,  33,  35, 115,  24,  26,
   0,  28,  23,   0,   0,   0,  34,  31,  32,  37,
  38,   0,   0,   0,   0,   0,  25,  27,   0,  31,
  32,  37,  38,   0,  74,  25,  27,  30,   0,  29,
   0,   0,   0,   0,  33,  35,   0,  24,  26,   0,
  28,  23,   0,  33,  35,  34,  24,  26,   0,  28,
  23, 113,   0, 114,  34,   0,   0, 115,  31,  32,
  37,  38,  25,  27, 156,   0,   0,  31,  32,  37,
  38,   0,   0,   0,  25,  27,   0,   0,   0,   0,
  33,  35,   0,  24,  26,   0,  28,  23,   0,   0,
   0,  34,  33,  35,   0,  24,  26,   0,  28,  23,
   0,   0,   0,  34,  31,  32,  37,  38,   0,  25,
  27, 113,   0,   0,   0,   0,  31,  32,  37,  38,
   0,   0,   0,   0,   0,   0,   0,  33,  35,   0,
  24,  26,   0,  28,  23,   0,   0,   0,  34,   0,
   0,   0,   0,   0,   0,   0,   0,   0,  25,  27,
   0,  31,  32,  37,  38,   0,   0,  25,  27,   0,
   0,   0,   0,   0,   0,   0,  33,  35,   0,  24,
  26,   0,  28,  23,   0,  33,  35,  34,  24,  26,
   0,  28,  23,   0,   0,   0,  34,   0,   0,   0,
  31,  32,  37,  38,   0,   0,   0,   0,   0,  31,
  32,  37,  38,   0,   0,   0,   0,   0,   0,   0,
   0,   0,   0,   0,  25,  27,   0,   0,   0,   0,
   0,   0,   0,  25,  27,   0,   0,   0,   0,   0,
   0,   0,  33,  35,   0,  24,  26,   0,  28,  23,
   0,  33,  35,  34,  24,  26,   0,  28,  23,   0,
   0,   0,  34,   0,   0,   0,  31,  32,  37,  38,
   0,   0,   0,   0,   0,  31,  32,  37,  38,   0,
   0,  25,  27,   0, 110, 111, 112, 109,   0, 159,
 160, 161,   0,   0,   0,   0,   0,  22,   0,  33,
  35,   0,  24,  26,   0,  28,  23,   0,   0,   0,
  34,   0,   0,   0,   0,   0,  54,   0,   0,   0,
   0,   0,   0,  31,  32,  37,  38,  54,  54,  80,
  81,   0,   0,   0,   0,   0,  54,   0,   0,   0,
   0,   0, 157,   0, 110, 111, 112, 109,   0, 159,
 160, 161,   0,   0,   0,   0,  54,   0,   0,   0,
  54,  54,  54,  54,  54,   0,   0,   0,   0,   0,
  54,   0,   0,   0,   0,   0,   0,   0,   0,   0,
  21,   0,   0,   0,   0,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,  54,   0,   0,   0,  52,
   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
  78,  79,   0,   0,   0,  54,  54,   0,   0,  83,
   0,   0,   0,   0,   0,   0,  54,   0,  54,   0,
   0,  54,   0,  54,  54,  54,  54,   0,   0,  52,
   0,   0,  54, 123, 124, 125, 126, 127,   0,   0,
   0,   0,   0,  52,   0,   0,   0,   0,   0,  97,
   0,   0,  54,  54,   0,  18,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,   0,  54,  52,  58,
  18,   0,   0,   0,   0,  72,   0,   0,   0,  54,
   0,  54,   0,   0,   0,  54,  54,   0,  52,  52,
   0,   0,  54,   0,   0,  18,  18,   0,  18,  52,
   0,  52,   0, 117,  52, 118,  52,  52,  52,  52,
   0,   0,   0,  54,  54,  52,   0,   0,   0, 128,
 130,   0,   0,   0, 133, 135, 136, 137,   0,   0,
   0,   0, 138,   0,   0,  52,  52,   0,   0,   0,
   0, 144,   0,   0,   0,  72,  72,   0,   0,   0,
  52,   0,   0,   0,   0,   0,   0,   0,   0,   0,
   0,   0,  52,   0,  52,   0,   0,   0,  52,  52,
   0,   0,   0,   0,   0,  52,   0,   0,   0,   0,
   0, 164, 165,   0,   0,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,  52,  52,   0,   0,
 179, 179,   0,   0,   0,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,   0, 191,   0, 193,
   0,   0,   0,   0,   0, 197,   0, 198,   0,   0,
   0,   0,   0, 204, 179,   0,   0,   0,   0,   0,
   0,   0,   0,   0,   0,   0,   0,   0,   0, 179,
 179,   0,   0,   0,   0,   0,   0,   0,   0, 179,
   0,   0, 225,   0, 226 };
short yypact[]={

-220,-1000,-249,-1000, -74, 183,-1000,-1000,-250, -22,
 -76, -21,-1000,-1000,-1000,-1000,-1000,-1000, 540, 681,
 681,  28,-297,-1000,  69,1044,  67,  65,  60, 996,
 996,-304,-304,-1000,-1000, -41,-1000,-1000, 996, 282,
-1000,-1000,-1000,-1000,-1000, 681, 681,-1000, 681, 152,
 -10,   9,  28, 996,-323, 996,  50,  40, 378,  39,
-282,-1000, 996, 996, 996, 996, 996,-1000,-1000, 996,
 987,-1000, 930,  15,1044, 996, 996, 996,-1000,-1000,
-1000,-1000, 996,-1000,-1000,-1000, -22, 330, 330,-1000,
 -22, 589, -22, -22,-1000,1044,1044, 996,-1000,  57,
  55,  52, 104,-279,-1000,  56,-104,-1000,1077,-1000,
-1000,-1000,-1000,-1000,-1000, -10,-1000,  -1, 921,-1000,
-1000,-1000,-1000,  51,  51,-1000,-1000,-1000, 996,-1000,
 882, 996, 996, 628,  35, 847, 835, 798, 552,-1000,
-265,-1000,-1000,-1000, 589,-1000,-1000,   8,-302,-302,
 738, 738, 411,-1000,-1000,-1000,-1000, -10,-314,-1000,
-1000,-1000, 238,-1000, 996, 996,-1000, 996,-292, 996,
-1000, 330,-253,-1000,-1000, 996,-1000, 996,  31, 540,
-1000,-1000,-1000, 738, 738, -19,  -4, -62, -40,1017,
-1000, 492,  23, 789,-1000,-1000,-1000, 996, 996, 738,
 738,-253,  49,  40, 378,  39,-285,-1000,-253, 457,
-293,-1000, 996,-1000, 996,-1000,-1000,-288,-1000,-1000,
-1000,-1000, -43, 218,  33, 750, 690, 218,  27,-253,
-1000,-1000,  25,-253, 330,-253, 330,-1000, 330,-1000,
-1000 };
short yypgo[]={

   0, 124, 123, 122, 121,  69,  38, 554, 120, 108,
1509,  57,  40, 119, 243, 118,1430, 116,  58,1347,
  54, 115,  45,  52,  41, 113,  43, 135, 521, 112,
 111 };
short yyr1[]={

   0,   1,   1,   2,   2,   2,   4,   4,   4,   6,
   6,   6,   6,   8,   8,   8,   8,   7,   7,   7,
   7,  13,  15,  15,  17,  12,  12,  19,  19,  19,
  19,  19,  16,  16,  16,  16,  16,  16,  16,  16,
  16,  16,  16,  16,  16,  16,  16,  16,  16,  16,
  16,  16,  16,  16,  16,  10,  10,  10,  14,  14,
  21,  21,  21,  21,  21,   3,   3,   3,   9,   9,
   9,   9,  20,  20,  20,  23,  23,  23,  24,  25,
  18,  26,  26,  26,  26,  26,  26,  26,  26,  26,
  26,  26,  26,  11,  11,  22,  22,  27,  27,  27,
  27,  27,  27,  27,  28,  28,  28,  28,  28,  28,
  28,  28,  28,  28,  28,   5,   5,  29,  30,  30,
  30 };
short yyr2[]={

   0,   3,   1,   4,   2,   0,   4,   2,   0,   3,
   3,   2,   3,   3,   3,   2,   3,   1,   1,   1,
   1,   2,   1,   2,   5,   3,   3,   1,   1,   1,
   4,   1,   1,   1,   1,   3,   4,   2,   8,   6,
   8,   6,   6,   3,   3,   3,   3,   3,   3,   2,
   2,   2,   2,   2,   2,   1,   2,   3,   1,   0,
   1,   4,   3,   6,   3,   3,   0,   2,   1,   1,
   1,   1,   1,   1,   0,   3,   3,   3,   1,   0,
   4,   1,   1,   1,   1,   1,   1,   3,   2,   2,
   2,   2,   3,   3,   3,   1,   1,   4,   2,   4,
   2,   1,   0,   1,   2,   2,   4,   2,   1,   2,
   2,   3,   2,   2,   3,   2,   0,   5,  10,   9,
   8 };
short yychk[]={

-1000,  -1,  -2, 256, 282,  -3, 284, 123,  -4, -21,
 283,  -9, 123, -18, -11, -12,  -8,  47, -10,  40,
 304, -16, -19, 312, 308, 287, 309, 288, 311,  45,
  43, 329, 330, 305, 316, 306, -15, 331, 332,  -5,
 284, -22, 284,  59, 123, 302, 303, 123,  44,  -5,
 -25, 314, -16, 313, -19,  40,  -8, -12, -10, -11,
  -9,  -9,  43,  45,  42,  47,  37, 329, 330, 301,
  40, -20, -10, -23,  40,  40,  40,  40, -16, -16,
 -19, -19,  91, -16, 125, -28, -27, -17, -29, -30,
 294, 295, 296, 297, 123, 285, 286, -10, 256, 289,
 291, 292,  -5,  -9,  -9,  -5,  -9, 125, -26, 320,
 317, 318, 319,  94,  36,  40, -18, -10, -10,  41,
  41,  41,  41, -16, -16, -16, -16, -16, -10,  41,
 -10,  44,  44, -10, -23, -10, -10, -10, -10, -22,
 -28, -28, -22, -22, -10, -22, -22,  -5, -20, -20,
  40,  40,  40, 125, 125, 123,  47, 315, -26, 322,
 323, 324, -26,  41, -10, -10,  41,  44,  44,  44,
  93, -13, 290, -22, 125, -24, 313, -24,  -7, -10,
 -11, -12,  -6,  40, 304,  -7, -27, 306,  -5, -26,
  41, -10, 306, -10, -28, -14, 284, -10, -10, 302,
 303,  41,  -6, -12, -10, -11,  -7,  -7,  41,  59,
 293, 125,  44,  41,  44,  41,  41,  -7,  -7, -14,
  41, -14,  -7,  59, 306, -10, -10,  59, -27,  41,
  41,  41, -27,  41, -14,  41, -14, -28, -14, -28,
 -28 };
short yydef[]={

   5,  -2,  66,   2,   0,   8,   4, 116,   1,  67,
   0,  60, 116,  68,  69,  70,  71,  79,   0,   0,
   0,  55,  32,  33,  34,  74,   0,   0,   0,   0,
   0,   0,   0,  27,  28,  29,  31,  22,   0, 102,
   7,  65,  95,  96, 116,   0,   0, 116,   0, 102,
   0,   0,  56,   0,  32,   0,  71,  70,   0,  69,
   0,  15,   0,   0,   0,   0,   0,  53,  54,   0,
   0,  37,  72,  73,   0,   0,   0,   0,  49,  50,
  51,  52,   0,  23,   3, 115,   0, 102, 102, 108,
   0,   0,   0,   0, 116,  74,  74, 101, 103,   0,
   0,   0, 102,  13,  14, 102,  62,  64,   0,  81,
  82,  83,  84,  85,  86,   0,  25,  93,   0,  16,
  26,  43,  94,  44,  45,  46,  47,  48,  57,  35,
   0,   0,   0,   0,   0,   0,   0,   0,   0, 104,
 105, 107, 109, 110,   0, 112, 113, 102,  98, 100,
   0,   0, 102,   6,  61, 116,  80,   0,  88,  89,
  90,  91,   0,  36,  75,  76,  77,   0,   0,   0,
  30, 102,  59, 111, 114,   0,  78,   0,   0,  17,
  18,  19,  20,   0,   0,   0,   0,  29, 102,  87,
  92,   0,   0,   0, 106,  21,  58,  97,  99,   0,
   0,  59,  20,  19,  17,  18,   0,  11,  59,   0,
   0,  63,   0,  39,   0,  41,  42,   9,  10,  24,
  12, 117,   0, 102,   0,   0,   0, 102,   0,  59,
  38,  40,   0,  59, 102,  59, 102, 120, 102, 119,
 118 };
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
# line 41 "GRAM.Y"
{ if (errorflag==0) winner = (node *)stat3(PROGRAM, yypvt[-2], yypvt[-1], yypvt[-0]); } break;
case 2:
# line 42 "GRAM.Y"
{ yyclearin; yyerror("bailing out"); } break;
case 3:
# line 46 "GRAM.Y"
{ yyval = yypvt[-1]; } break;
case 5:
# line 48 "GRAM.Y"
{ yyval = (hack)nullstat; } break;
case 6:
# line 52 "GRAM.Y"
{ yyval = yypvt[-1]; } break;
case 8:
# line 54 "GRAM.Y"
{ yyval = (hack)nullstat; } break;
case 9:
# line 58 "GRAM.Y"
{ yyval = op2(BOR, yypvt[-2], yypvt[-0]); } break;
case 10:
# line 59 "GRAM.Y"
{ yyval = op2(AND, yypvt[-2], yypvt[-0]); } break;
case 11:
# line 60 "GRAM.Y"
{ yyval = op1(NOT, yypvt[-0]); } break;
case 12:
# line 61 "GRAM.Y"
{ yyval = yypvt[-1]; } break;
case 13:
# line 65 "GRAM.Y"
{ yyval = op2(BOR, yypvt[-2], yypvt[-0]); } break;
case 14:
# line 66 "GRAM.Y"
{ yyval = op2(AND, yypvt[-2], yypvt[-0]); } break;
case 15:
# line 67 "GRAM.Y"
{ yyval = op1(NOT, yypvt[-0]); } break;
case 16:
# line 68 "GRAM.Y"
{ yyval = yypvt[-1]; } break;
case 17:
# line 72 "GRAM.Y"
{ yyval = op2(NE, yypvt[-0], valtonode(lookup("$zero&null", symtab, 0), CCON)); } break;
case 22:
# line 83 "GRAM.Y"
{ yyval = valtonode(yypvt[-0], CFLD); } break;
case 23:
# line 84 "GRAM.Y"
{ yyval = op1(INDIRECT, yypvt[-0]); } break;
case 24:
# line 88 "GRAM.Y"
{ yyval = yypvt[-2]; } break;
case 25:
# line 92 "GRAM.Y"
{ yyval = op2(yypvt[-1], yypvt[-2], makedfa(yypvt[-0])); } break;
case 26:
# line 93 "GRAM.Y"
{ yyval = yypvt[-1]; } break;
case 27:
# line 97 "GRAM.Y"
{ yyval = valtonode(yypvt[-0], CCON); } break;
case 28:
# line 98 "GRAM.Y"
{ yyval = valtonode(yypvt[-0], CCON); } break;
case 29:
# line 99 "GRAM.Y"
{ yyval = valtonode(yypvt[-0], CVAR); } break;
case 30:
# line 100 "GRAM.Y"
{ yyval = op2(ARRAY, yypvt[-3], yypvt[-1]); } break;
case 33:
# line 105 "GRAM.Y"
{ yyval = op1(GETLINE, 0); } break;
case 34:
# line 106 "GRAM.Y"
{ yyval = op2(FNCN, yypvt[-0], valtonode(lookup("$record", symtab, 0), CFLD));
			} break;
case 35:
# line 108 "GRAM.Y"
{ yyval = op2(FNCN, yypvt[-2], valtonode(lookup("$record", symtab, 0), CFLD));
			} break;
case 36:
# line 110 "GRAM.Y"
{ yyval = op2(FNCN, yypvt[-3], yypvt[-1]); } break;
case 37:
# line 111 "GRAM.Y"
{ yyval = op1(yypvt[-1], yypvt[-0]); } break;
case 38:
# line 113 "GRAM.Y"
{ yyval = op3(SUBSTR, yypvt[-5], yypvt[-3], yypvt[-1]); } break;
case 39:
# line 115 "GRAM.Y"
{ yyval = op3(SUBSTR, yypvt[-3], yypvt[-1], nullstat); } break;
case 40:
# line 117 "GRAM.Y"
{ yyval = op3(SPLIT, yypvt[-5], yypvt[-3], yypvt[-1]); } break;
case 41:
# line 119 "GRAM.Y"
{ yyval = op3(SPLIT, yypvt[-3], yypvt[-1], nullstat); } break;
case 42:
# line 121 "GRAM.Y"
{ yyval = op2(INDEX, yypvt[-3], yypvt[-1]); } break;
case 43:
# line 122 "GRAM.Y"
{ yyval = yypvt[-1]; } break;
case 44:
# line 123 "GRAM.Y"
{ yyval = op2(ADD, yypvt[-2], yypvt[-0]); } break;
case 45:
# line 124 "GRAM.Y"
{ yyval = op2(MINUS, yypvt[-2], yypvt[-0]); } break;
case 46:
# line 125 "GRAM.Y"
{ yyval = op2(MULT, yypvt[-2], yypvt[-0]); } break;
case 47:
# line 126 "GRAM.Y"
{ yyval = op2(DIVIDE, yypvt[-2], yypvt[-0]); } break;
case 48:
# line 127 "GRAM.Y"
{ yyval = op2(MOD, yypvt[-2], yypvt[-0]); } break;
case 49:
# line 128 "GRAM.Y"
{ yyval = op1(UMINUS, yypvt[-0]); } break;
case 50:
# line 129 "GRAM.Y"
{ yyval = yypvt[-0]; } break;
case 51:
# line 130 "GRAM.Y"
{ yyval = op1(PREINCR, yypvt[-0]); } break;
case 52:
# line 131 "GRAM.Y"
{ yyval = op1(PREDECR, yypvt[-0]); } break;
case 53:
# line 132 "GRAM.Y"
{ yyval= op1(POSTINCR, yypvt[-1]); } break;
case 54:
# line 133 "GRAM.Y"
{ yyval= op1(POSTDECR, yypvt[-1]); } break;
case 56:
# line 138 "GRAM.Y"
{ yyval = op2(CAT, yypvt[-1], yypvt[-0]); } break;
case 57:
# line 139 "GRAM.Y"
{ yyval = stat2(yypvt[-1], yypvt[-2], yypvt[-0]); } break;
case 60:
# line 148 "GRAM.Y"
{ yyval = stat2(PASTAT, yypvt[-0], genprint()); } break;
case 61:
# line 149 "GRAM.Y"
{ yyval = stat2(PASTAT, yypvt[-3], yypvt[-1]); } break;
case 62:
# line 150 "GRAM.Y"
{ yyval = pa2stat(yypvt[-2], yypvt[-0], genprint()); } break;
case 63:
# line 152 "GRAM.Y"
{ yyval = pa2stat(yypvt[-5], yypvt[-3], yypvt[-1]); } break;
case 64:
# line 153 "GRAM.Y"
{ yyval = stat2(PASTAT, nullstat, yypvt[-1]); } break;
case 65:
# line 157 "GRAM.Y"
{ yyval = linkum(yypvt[-2], yypvt[-1]); } break;
case 66:
# line 158 "GRAM.Y"
{ yyval = (hack)nullstat; } break;
case 67:
# line 159 "GRAM.Y"
{ yyval = linkum(yypvt[-1], yypvt[-0]); } break;
case 68:
# line 163 "GRAM.Y"
{ yyval = op2(MATCH, valtonode(lookup("$record", symtab, 0), CFLD), makedfa(yypvt[-0]));
		} break;
case 74:
# line 173 "GRAM.Y"
{ yyval = valtonode(lookup("$record", symtab, 0), CFLD); } break;
case 75:
# line 177 "GRAM.Y"
{yyval = linkum(yypvt[-2], yypvt[-0]); } break;
case 76:
# line 178 "GRAM.Y"
{yyval = linkum(yypvt[-2], yypvt[-0]); } break;
case 77:
# line 179 "GRAM.Y"
{yyval = yypvt[-1]; } break;
case 79:
# line 187 "GRAM.Y"
{ startreg(); } break;
case 80:
# line 189 "GRAM.Y"
{ yyval = yypvt[-1]; } break;
case 81:
# line 193 "GRAM.Y"
{ yyval = op2(CHAR, (node *) 0, yypvt[-0]); } break;
case 82:
# line 194 "GRAM.Y"
{ yyval = op2(DOT, (node *) 0, (node *) 0); } break;
case 83:
# line 195 "GRAM.Y"
{ yyval = op2(CCL, (node *) 0, cclenter(yypvt[-0])); } break;
case 84:
# line 196 "GRAM.Y"
{ yyval = op2(NCCL, (node *) 0, cclenter(yypvt[-0])); } break;
case 85:
# line 197 "GRAM.Y"
{ yyval = op2(CHAR, (node *) 0, HAT); } break;
case 86:
# line 198 "GRAM.Y"
{ yyval = op2(CHAR, (node *) 0 ,(node *) 0); } break;
case 87:
# line 199 "GRAM.Y"
{ yyval = op2(OR, yypvt[-2], yypvt[-0]); } break;
case 88:
# line 201 "GRAM.Y"
{ yyval = op2(CAT, yypvt[-1], yypvt[-0]); } break;
case 89:
# line 202 "GRAM.Y"
{ yyval = op2(STAR, yypvt[-1], (node *) 0); } break;
case 90:
# line 203 "GRAM.Y"
{ yyval = op2(PLUS, yypvt[-1], (node *) 0); } break;
case 91:
# line 204 "GRAM.Y"
{ yyval = op2(QUEST, yypvt[-1], (node *) 0); } break;
case 92:
# line 205 "GRAM.Y"
{ yyval = yypvt[-1]; } break;
case 93:
# line 210 "GRAM.Y"
{ yyval = op2(yypvt[-1], yypvt[-2], yypvt[-0]); } break;
case 94:
# line 212 "GRAM.Y"
{ yyval = yypvt[-1]; } break;
case 97:
# line 222 "GRAM.Y"
{ yyval = stat3(yypvt[-3], yypvt[-2], yypvt[-1], yypvt[-0]); } break;
case 98:
# line 224 "GRAM.Y"
{ yyval = stat3(yypvt[-1], yypvt[-0], nullstat, nullstat); } break;
case 99:
# line 226 "GRAM.Y"
{ yyval = stat3(yypvt[-3], yypvt[-2], yypvt[-1], yypvt[-0]); } break;
case 100:
# line 228 "GRAM.Y"
{ yyval = stat3(yypvt[-1], yypvt[-0], nullstat, nullstat); } break;
case 101:
# line 229 "GRAM.Y"
{ yyval = exptostat(yypvt[-0]); } break;
case 102:
# line 230 "GRAM.Y"
{ yyval = (hack)nullstat; } break;
case 103:
# line 231 "GRAM.Y"
{ yyclearin; yyerror("illegal statement"); } break;
case 105:
# line 236 "GRAM.Y"
{ yyval = stat3(IF, yypvt[-1], yypvt[-0], nullstat); } break;
case 106:
# line 238 "GRAM.Y"
{ yyval = stat3(IF, yypvt[-3], yypvt[-2], yypvt[-0]); } break;
case 107:
# line 239 "GRAM.Y"
{ yyval = stat2(WHILE, yypvt[-1], yypvt[-0]); } break;
case 109:
# line 241 "GRAM.Y"
{ yyval = stat1(NEXT, 0); } break;
case 110:
# line 242 "GRAM.Y"
{ yyval = stat1(EXIT, 0); } break;
case 111:
# line 243 "GRAM.Y"
{ yyval = stat1(EXIT, yypvt[-1]); } break;
case 112:
# line 244 "GRAM.Y"
{ yyval = stat1(BREAK, 0); } break;
case 113:
# line 245 "GRAM.Y"
{ yyval = stat1(CONTINUE, 0); } break;
case 114:
# line 246 "GRAM.Y"
{ yyval = yypvt[-1]; } break;
case 115:
# line 250 "GRAM.Y"
{ yyval = linkum(yypvt[-1], yypvt[-0]); } break;
case 116:
# line 251 "GRAM.Y"
{ yyval = (hack)nullstat; } break;
case 117:
# line 255 "GRAM.Y"
{ yyval = yypvt[-2]; } break;
case 118:
# line 260 "GRAM.Y"
{ yyval = stat4(FOR, yypvt[-7], yypvt[-5], yypvt[-3], yypvt[-0]); } break;
case 119:
# line 262 "GRAM.Y"
{ yyval = stat4(FOR, yypvt[-6], nullstat, yypvt[-3], yypvt[-0]); } break;
case 120:
# line 264 "GRAM.Y"
{ yyval = stat3(IN, yypvt[-5], yypvt[-3], yypvt[-0]); } break;
		}
		goto yystack;  /* stack new state and value */

	}
