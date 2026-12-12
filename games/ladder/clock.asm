; Read the low word of the IBM PC BIOS tick counter without calling a
; video or clock interrupt owned by a Concurrent XIOS.
codeseg segment para public 'code'
        assume cs:codeseg
        public pc_ticks_
pc_ticks_ proc near
        push es
        mov ax,40h
        mov es,ax
        mov ax,es:[6ch]
        pop es
        ret
pc_ticks_ endp
codeseg ends
        end
