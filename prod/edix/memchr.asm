; Replace the Aztec library's memchr. Its small-memory version scans ES:DI
; without setting ES, and CP/M-86 1.1 returns from file calls with ES changed.
; char *memchr(area, byte, count) returns 0 when the byte is absent.
codeseg segment para public 'code'
        assume cs:codeseg
        public memchr_

memchr_ proc near
        push bp
        mov bp,sp
        push di
        push ds
        pop es
        cld
        mov di,[bp+4]
        mov al,[bp+6]
        mov cx,[bp+8]
        jcxz absent
        repne scasb
        jne absent
        lea ax,[di-1]
        jmp short done
absent:
        xor ax,ax
done:
        pop di
        pop bp
        ret
memchr_ endp
