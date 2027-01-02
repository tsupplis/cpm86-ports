; int getuhuff(void)
; Follow the bits of the file through the decoding tree to a leaf. Returns
; its value, or -1 at the end token, the end of the file or a cyclic tree.
; The tree is Dnode, see unsq.c: a child >= 0 is a node, and another child c
; is the value -(c + 1).

SPEOF   equ     256             ; end token, and the most nodes on a path
SQTREE  equ     3               ; SQ_TREE in unsq.h

dataseg segment para public 'data'
        extrn   Dnode_:word,Bpos_:word,Curin_:word,Sqerr_:word
dataseg ends
dgroup  group   dataseg
codeseg segment para public 'code'
        assume  cs:codeseg,ds:dgroup
        extrn   nextin_:near
        public  getuhuff_
getuhuff_ proc near
        xor     bx,bx           ; offset of the current node
        mov     cx,SPEOF
        mov     dx,Curin_       ; remaining bits, next one lowest
        mov     ax,Bpos_        ; bits used from the last byte, less 1
bit:    inc     ax
        cmp     ax,7
        ja      refill
have:   shr     dx,1
        jnc     left
        inc     bx
        inc     bx
left:   mov     bx,word ptr Dnode_[bx]
        or      bx,bx
        js      leaf
        shl     bx,1
        shl     bx,1
        loop    bit
        mov     Sqerr_,SQTREE
        mov     ax,-1
        ret
refill: push    bx
        push    cx
        call    nextin_
        pop     cx
        pop     bx
        mov     dx,ax
        inc     ax
        jz      fail
        xor     ax,ax
        jmp     short have
leaf:   mov     Curin_,dx
        mov     Bpos_,ax
        mov     ax,bx
        not     ax
        cmp     ax,SPEOF
        jne     done
fail:   mov     ax,-1
done:   ret
getuhuff_ endp
codeseg ends
        end
