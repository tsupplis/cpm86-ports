; void crc32_add(unsigned long *crc, const char *data, unsigned count)
; Reflected CRC-32, polynomial EDB88320h. See crc32.h.
;
; The table entry for a byte is the sum of one entry per nibble, so two tables
; of 16 replace one of 256 and keep the data to 128 bytes. Each entry holds
; the low word, then the high word.
dataseg segment para public 'data'
low_nibble  dw 00000h,00000h, 03096h,07707h, 0612ch,0ee0eh, 051bah,09909h
            dw 0c419h,0076dh, 0f48fh,0706ah, 0a535h,0e963h, 095a3h,09e64h
            dw 08832h,00edbh, 0b8a4h,079dch, 0e91eh,0e0d5h, 0d988h,097d2h
            dw 04c2bh,009b6h, 07cbdh,07eb1h, 02d07h,0e7b8h, 01d91h,090bfh
high_nibble dw 00000h,00000h, 01064h,01db7h, 020c8h,03b6eh, 030ach,026d9h
            dw 04190h,076dch, 051f4h,06b6bh, 06158h,04db2h, 0713ch,05005h
            dw 08320h,0edb8h, 09344h,0f00fh, 0a3e8h,0d6d6h, 0b38ch,0cb61h
            dw 0c2b0h,09b64h, 0d2d4h,086d3h, 0e278h,0a00ah, 0f21ch,0bdbdh
dataseg ends
dgroup  group dataseg

codeseg segment para public 'code'
        assume cs:codeseg,ds:dgroup
        public crc32_add_
crc32_add_ proc near
        push bp
        mov bp,sp
        push si
        push di
        mov bx,[bp+4]
        mov ax,[bx]             ; DX:AX = checksum
        mov dx,[bx+2]
        mov si,[bp+6]
        mov cx,[bp+8]
        jcxz done
next_byte:
        mov bl,al               ; BX = (checksum ^ byte) & 255
        xor bl,[si]
        xor bh,bh
        inc si
        mov al,ah               ; checksum >>= 8
        mov ah,dl
        mov dl,dh
        xor dh,dh
        shl bx,1                ; four bytes for each entry
        shl bx,1
        mov di,bx
        and bx,3ch
        xor ax,word ptr low_nibble[bx]
        xor dx,word ptr low_nibble+2[bx]
        mov bx,di
        shr bx,1
        shr bx,1
        shr bx,1
        shr bx,1
        and bx,3ch
        xor ax,word ptr high_nibble[bx]
        xor dx,word ptr high_nibble+2[bx]
        loop next_byte
done:
        mov bx,[bp+4]
        mov [bx],ax
        mov [bx+2],dx
        pop di
        pop si
        pop bp
        ret
crc32_add_ endp
codeseg ends
        end
