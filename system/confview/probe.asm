; Real-mode CPU classification and read-only system ROM search.
; The Aztec small model passes arguments on the stack and returns AX.
codeseg segment para public 'code'
        assume cs:codeseg
        public cpu_class_,rom_find_

; Preserve the caller's flags. Before the 286 the upper nibble reads as
; ones. Of these CPUs only the 8086/88 shifts by the full count in CL.
cpu_class_ proc near
        pushf
; NEC ignores the immediate radix of AAD. Identify it before trying
; POPF with zero: flag 15 controls the NEC native/emulation mode.
        mov     ax,0101h
        db      0d5h,10h
        cmp     al,11
        jne     intel_cpu
        mov     ax,5
        jmp     short classified
intel_cpu:
        xor     ax,ax
        push    ax
        popf
        pushf
        pop     dx
        and     dx,0f000h
        cmp     dx,0f000h
        jne     newer
        mov     ax,1
        mov     cl,32
        shl     ax,cl
        jmp     short classified
newer:
        mov     ax,2
        mov     dx,7000h
        push    dx
        popf
        pushf
        pop     dx
        test    dx,7000h
        jz      classified

; Only 386+ reach the operand-size prefixes. Test EFLAGS.AC with the
; stack aligned, then restore both EFLAGS and the original stack pointer.
        inc     ax
        mov     cx,sp
        and     sp,0fffch
        db      66h,9ch,66h,5ah         ; pushfd / pop edx
        db      66h,52h                 ; push edx (saved flags)
        db      66h,81h,0f2h,0,0,4,0   ; xor edx,40000h
        db      66h,52h,66h,9dh         ; push edx / popfd
        db      66h,9ch,66h,5ah         ; pushfd / pop edx
        db      66h,9dh                 ; restore original EFLAGS
        mov     sp,cx
        db      66h,0f7h,0c2h,0,0,4,0  ; test edx,40000h
        jz      classified
        inc     ax
classified:
        popf
        ret
cpu_class_ endp

; Search F000:0000 through F000:FFFF, ignoring case, for a signature of at
; least two uppercase ASCII characters that starts with a letter. SCASB finds
; each candidate, one pass per case of the first letter. Never wrap a partial
; match at the segment boundary.
rom_find_ proc near
        push    bp
        mov     bp,sp
        push    es
        push    si
        push    di
        push    bx
        mov     ax,0f000h
        mov     es,ax
        mov     bx,[bp+4]
        mov     al,[bx]
        call    rom_scan
        jz      rom_done
        or      al,20h
        call    rom_scan
rom_done:
        mov     ax,1
        jz      rom_return
        xor     ax,ax
rom_return:
        pop     bx
        pop     di
        pop     si
        pop     es
        pop     bp
        ret
rom_find_ endp

; AL = first character as stored in the ROM, DS:BX = signature, ES = ROM.
; Returns ZF set if found. Changes AH, CX, DL, SI, DI and BP.
rom_scan proc near
        cld
        xor     di,di
        mov     cx,0ffffh               ; the last byte cannot start a match
rom_next:
        repne scasb
        jne     rom_end
        mov     bp,di
        mov     si,bx
rom_char:
        inc     si
        mov     ah,[si]
        or      ah,ah
        jz      rom_end
        or      di,di
        jz      rom_miss
        mov     dl,es:[di]
        inc     di
        cmp     dl,'a'
        jb      rom_test
        cmp     dl,'z'
        ja      rom_test
        sub     dl,32
rom_test:
        cmp     ah,dl
        je      rom_char
rom_miss:
        mov     di,bp
        or      cx,cx                   ; REPNE with CX=0 leaves the flags
        jnz     rom_next
        inc     cx                      ; clear ZF
rom_end:
        ret
rom_scan endp
codeseg ends
        end
