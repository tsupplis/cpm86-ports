; Query the active IBM PC display without disturbing the current mode.
; Concurrent XIOS owns the video BIOS: the caller passes zero to use
; only the BIOS data area there, and lets gfx_mode probe XIOS for VGA.
codeseg segment para public 'code'
        assume cs:codeseg
        public bjvideo_
bjvideo_ proc near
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
        jne ega_probe
        cmp bl,7                ; VGA monochrome or color
        je  vga
        cmp bl,8
        je  vga
        cmp bl,4                ; EGA with color monitor
        je  ega
        jmp short crt
ega_probe:
        mov ax,1200h
        mov bx,0FF10h           ; EGA configuration, BH=0 for color
        int 10h
        or  bh,bh
        jnz crt
ega:    mov ax,0Dh
        jmp short done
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
bjvideo_ endp

; Fill rows of an even byte width in a video-memory segment. CGA callers
; submit each scanline bank separately; VGA callers submit a linear page.
        public bjfill_
bjfill_ proc near
        push bp
        mov bp,sp
        push es
        push di
        push bx
        mov ax,4[bp]            ; segment, offset, width, rows, stride, pattern
        mov es,ax
        mov di,6[bp]
        mov bx,12[bp]
        sub bx,8[bp]
        mov dx,10[bp]
        mov al,14[bp]
        mov ah,al
        cld
fillrow:
        mov cx,8[bp]
        shr cx,1
        rep stosw
        add di,bx
        dec dx
        jnz fillrow
        pop bx
        pop di
        pop es
        pop bp
        ret
bjfill_ endp

; Copy eight rows of eight palette bytes from a near tile in DS.
        public bjblit_
bjblit_ proc near
        push bp
        mov bp,sp
        push es
        push di
        push si
        mov ax,0A000h
        mov es,ax
        mov di,4[bp]
        mov si,6[bp]
        mov dx,8
        cld
tilerow:
        mov cx,4
        rep movsw
        add di,312
        dec dx
        jnz tilerow
        pop si
        pop di
        pop es
        pop bp
        ret
bjblit_ endp
; EGA mode 0Dh. Fill whole bytes (eight pixels) using write mode 2,
; restoring mode 0 before interrupts resume on each scanline.
        public bjefill_
bjefill_ proc near
        push bp
        mov bp,sp
        push es
        push di
        push bx
        mov ax,0A000h
        mov es,ax
        mov di,4[bp]
        mov bx,8[bp]
        cld
efrow:  pushf
        cli
        mov dx,03CEh
        mov ax,0205h
        out dx,ax
        mov al,byte ptr 10[bp]
        mov cx,6[bp]
        rep stosb
        mov ax,0005h
        out dx,ax
        popf
        add di,40
        sub di,6[bp]
        dec bx
        jnz efrow
        pop bx
        pop di
        pop es
        pop bp
        ret
bjefill_ endp

; Mode 13h opaque 8x8 ROM glyph, same vector 43h as the XIOS renderer.
; The compiler passes printable ASCII and an in-bounds screen offset.
        public bjglyph_
bjglyph_ proc near
        push bp
        mov bp,sp
        push ds
        push es
        push si
        push di
        push bx
        xor ax,ax
        mov es,ax
        lds si,es:[010Ch]
        mov ax,6[bp]
        mov cl,3
        shl ax,cl
        add si,ax
        mov ax,0A000h
        mov es,ax
        mov di,4[bp]
        mov bh,byte ptr 8[bp]
        mov bl,8
        cld
glyphrow:
        lodsb
        mov dl,al
        mov cx,8
glyphbit:
        xor al,al
        shl dl,1
        jnc glyphstore
        mov al,bh
glyphstore:
        stosb
        loop glyphbit
        add di,312
        dec bl
        jnz glyphrow
        pop bx
        pop di
        pop si
        pop es
        pop ds
        pop bp
        ret
bjglyph_ endp
codeseg ends
        end
