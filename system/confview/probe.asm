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

; Scan F000:0000 through F000:FFFF for an uppercase ASCII signature.
; A mismatch resumes one byte after the candidate. Never wrap a partial
; match at the segment boundary. Preserve the C data segment throughout.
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
        xor     di,di
rom_next:
        mov     si,bx
        mov     dx,di
rom_char:
        mov     al,[si]
        or      al,al
        jz      rom_yes
        mov     ah,es:[di]
        cmp     ah,'a'
        jb      rom_test
        cmp     ah,'z'
        ja      rom_test
        sub     ah,32
rom_test:
        cmp     al,ah
        jne     rom_miss
        inc     si
        inc     di
        jnz     rom_char
        cmp     byte ptr [si],0
        je      rom_yes
rom_miss:
        mov     di,dx
        inc     di
        jnz     rom_next
        xor     ax,ax
        jmp     short rom_done
rom_yes:
        mov     ax,1
rom_done:
        pop     bx
        pop     di
        pop     si
        pop     es
        pop     bp
        ret
rom_find_ endp
codeseg ends
        end
