; gfx_mode checks the XIOS capabilities on Concurrent. On BIOS systems
; it issues the mode request directly, so detect a color EGA/VGA first.
codeseg segment para public 'code'
        assume cs:codeseg
        public color_adapter_
color_adapter_ proc near
        push bp
        push bx
        mov ax,1A00h
        xor bx,bx
        int 10h
        cmp al,1Ah
        jne ega_probe
        cmp bl,4
        je has_tiles
        cmp bl,7
        je has_tiles
        cmp bl,8
        jne no_tiles
has_tiles:
        mov ax,1
        jmp short probe_done
ega_probe:
        mov ax,1200h
        mov bx,0FF10h
        int 10h
        or bh,bh
        jz has_tiles
no_tiles:
        xor ax,ax
probe_done:
        pop bx
        pop bp
        ret
color_adapter_ endp
codeseg ends
        end
