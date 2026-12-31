; Keep DOS from ending EDIX while it holds unsaved text.
; guard() takes over Ctrl-C and critical errors for the editing session.
; unguard() restores the BREAK flag. DOS restores both vectors on exit.
codeseg segment para public 'code'
        assume cs:codeseg
        public guard_, unguard_

; A .COM program has CS = DS, so this state can live beside the code.
major   db 0                    ; DOS major version, 0 on DOS 1.x
breaks  db 0                    ; user's BREAK flag, DOS 2 and later

guard_  proc near
        push bp
        push si
        push di
        push ds
        push es
        mov ah,30h              ; DOS 1.x returns AL = 0
        int 21h
        mov cs:major,al
        cmp al,2
        jb vectors
        ; With BREAK ON, DOS 2 and later poll Ctrl-C during file calls.
        ; Ctrl-C is Copy. Turn polling off so DOS does not echo ^C either.
        mov ax,3300h
        int 21h
        mov cs:breaks,dl
        mov ax,3301h
        xor dl,dl
        int 21h
vectors:
        push cs
        pop ds
        mov dx,offset ctrlc
        mov ax,2523h
        int 21h
        mov dx,offset critical
        mov ax,2524h
        int 21h
        pop es
        pop ds
        pop di
        pop si
        pop bp
        ret
guard_  endp

unguard_ proc near
        cmp cs:major,2
        jb unguarded
        push bp
        push si
        push di
        push ds
        push es
        mov dl,cs:breaks
        mov ax,3301h
        int 21h
        pop es
        pop ds
        pop di
        pop si
        pop bp
unguarded:
        ret
unguard_ endp

; Resume the interrupted DOS call.
ctrlc:
        iret

; DOS 3 and later accept Fail and return an error from the call.
; Earlier versions offer only Ignore, Retry and Abort. There, drop the
; return into DOS (IP, CS, flags), reload the registers DOS saved on this
; stack at INT 21h, and return to EDIX as if the call had failed. AL = FFh
; is the FCB error status. CX = 0 reports that no records were moved.
critical:
        cmp cs:major,3
        jb unwind
        mov al,3
        iret
unwind:
        add sp,6
        pop ax
        pop bx
        pop cx
        pop dx
        pop si
        pop di
        pop bp
        pop ds
        pop es
        mov al,0ffh
        xor cx,cx
        iret
codeseg ends
        end
