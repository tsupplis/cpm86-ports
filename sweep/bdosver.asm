; Aztec bdos() returns AL only. Function 12 also identifies the OS and
; processor in AH, needed to distinguish the last-record conventions.
codeseg segment para public 'code'
        assume cs:codeseg
        public bdosver_
bdosver_ proc near
        push bp
        push ds
        push es
        push di
        push si
        mov cx,12
        int 0e0h
        pop si
        pop di
        pop es
        pop ds
        pop bp
        ret
bdosver_ endp
codeseg ends
        end
