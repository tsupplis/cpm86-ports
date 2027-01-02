E000R
10 H = 35 : DIM A(H) : X = 0 : N = H
16 A(N) = 1 : N = N - 1 : IF N > 2 THEN 16
20 A(2) = 2 : A(1) = 0
23 H = H - 1 : N = H
25 A(N+1) = X MOD N : X = ( 10 * A(N) ) + ( X / N ) : N = N - 1 : IF N > 0 THEN 25
30 PRINT X; : IF H > 9 THEN 23
40 PRINT "" : PRINT "DONE" : END
RUN
