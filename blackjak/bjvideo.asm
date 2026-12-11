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
codeseg ends
        end
