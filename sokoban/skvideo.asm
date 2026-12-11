; Query the active IBM PC display without disturbing the current mode.
; Concurrent XIOS owns the video BIOS: the caller passes zero to use
; only the BIOS data area there, and lets gfx_mode probe XIOS for VGA.
codeseg segment para public 'code'
        assume cs:codeseg
        public skvideo_
skvideo_ proc near
        push bp
        mov bp,sp
        push bx
        push es
        cmp word ptr 4[bp],0
        je  crt
        mov ax,1A00h           ; VGA display combination, BL = active adapter
        xor bx,bx
        int 10h
        cmp al,1Ah
        jne crt
        cmp bl,7                ; VGA monochrome or color
        je  vga
        cmp bl,8
        je  vga
crt:    mov ax,40h
        mov es,ax
        xor ax,ax               ; monochrome or unknown: stay in text
        cmp word ptr es:[63h],3D4h
        jne done
        mov ax,4                ; active color CRT controller supports CGA
        jmp short done
vga:    mov ax,13h
done:   pop es
        pop bx
        pop bp
        ret
skvideo_ endp
codeseg ends
        end
