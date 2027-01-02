; 6502 processor for the Aztec C small model. It implements cpu.h.
;
; The opcode tables follow Reinette, the French Apple 1 emulator.
; Copyright (c) 2018, 2019 Arthur Ferreira. MIT license, see LICENSE.md.
;
; An opcode jumps through first to an addressing mode, which puts the
; operand address in DI and jumps through second to the instruction.
; Opcodes without an operand in memory go straight to the instruction.
;
; Registers while the 6502 runs:
;   AH  A               CL  X               CH  Y
;   DL  0 when Z is set DH  N in bit 7
;   ES:SI  PC           DI  operand address
;   BX  opcode * 2      BP  instructions left + 1
;   AL  scratch

NEGATIVE equ    80h
VFLAG   equ     40h
UNUSED  equ     20h
BREAK   equ     10h
DECIMAL equ     8
INTOFF  equ     4
ZERO    equ     2
CARRY   equ     1

DEVICES equ     0D000h          ; bus.h handles writes from here up,
DEVEND  equ     0D100h          ; and reads below this address.

dataseg segment para public 'data'
space   dw      0               ; Segment of the 64K address space.
pc      dw      0
accum   db      0
xreg    db      0
yreg    db      0
sreg    db      0
zeroval db      0
signval db      0
cflag   db      0               ; 0 or 1
oflag   db      0               ; V is set when this is not 0.
modes   db      0               ; DECIMAL and INTOFF

first   dw      o_brk, m_idx, o_brk, o_brk, o_brk, m_zpg, m_zpg, o_brk
        dw      o_php, m_imm, o_asla, o_brk, o_brk, m_abs, m_abs, o_brk
        dw      o_bpl, m_idy, o_brk, o_brk, o_brk, m_zpx, m_zpx, o_brk
        dw      o_clc, m_aby, o_brk, o_brk, o_brk, m_abx, m_abx, o_brk
        dw      o_jsr, m_idx, o_brk, o_brk, m_zpg, m_zpg, m_zpg, o_brk
        dw      o_plp, m_imm, o_rola, o_brk, m_abs, m_abs, m_abs, o_brk
        dw      o_bmi, m_idy, o_brk, o_brk, o_brk, m_zpx, m_zpx, o_brk
        dw      o_sec, m_aby, o_brk, o_brk, o_brk, m_abx, m_abx, o_brk
        dw      o_rti, m_idx, o_brk, o_brk, o_brk, m_zpg, m_zpg, o_brk
        dw      o_pha, m_imm, o_lsra, o_brk, m_abs, m_abs, m_abs, o_brk
        dw      o_bvc, m_idy, o_brk, o_brk, o_brk, m_zpx, m_zpx, o_brk
        dw      o_cli, m_aby, o_brk, o_brk, o_brk, m_abx, m_abx, o_brk
        dw      o_rts, m_idx, o_brk, o_brk, o_brk, m_zpg, m_zpg, o_brk
        dw      o_pla, m_imm, o_rora, o_brk, m_ind, m_abs, m_abs, o_brk
        dw      o_bvs, m_idy, o_brk, o_brk, o_brk, m_zpx, m_zpx, o_brk
        dw      o_sei, m_aby, o_brk, o_brk, o_brk, m_abx, m_abx, o_brk
        dw      o_brk, m_idx, o_brk, o_brk, m_zpg, m_zpg, m_zpg, o_brk
        dw      o_dey, o_brk, o_txa, o_brk, m_abs, m_abs, m_abs, o_brk
        dw      o_bcc, m_idy, o_brk, o_brk, m_zpx, m_zpx, m_zpy, o_brk
        dw      o_tya, m_aby, o_txs, o_brk, o_brk, m_abx, o_brk, o_brk
        dw      m_imm, m_idx, m_imm, o_brk, m_zpg, m_zpg, m_zpg, o_brk
        dw      o_tay, m_imm, o_tax, o_brk, m_abs, m_abs, m_abs, o_brk
        dw      o_bcs, m_idy, o_brk, o_brk, m_zpx, m_zpx, m_zpy, o_brk
        dw      o_clv, m_aby, o_tsx, o_brk, m_abx, m_abx, m_aby, o_brk
        dw      m_imm, m_idx, o_brk, o_brk, m_zpg, m_zpg, m_zpg, o_brk
        dw      o_iny, m_imm, o_dex, o_brk, m_abs, m_abs, m_abs, o_brk
        dw      o_bne, m_idy, o_brk, o_brk, o_brk, m_zpx, m_zpx, o_brk
        dw      o_cld, m_aby, o_brk, o_brk, o_brk, m_abx, m_abx, o_brk
        dw      m_imm, m_idx, o_brk, o_brk, m_zpg, m_zpg, m_zpg, o_brk
        dw      o_inx, m_imm, o_nop, o_brk, m_abs, m_abs, m_abs, o_brk
        dw      o_beq, m_idy, o_brk, o_brk, o_brk, m_zpx, m_zpx, o_brk
        dw      o_sed, m_aby, o_brk, o_brk, o_brk, m_abx, m_abx, o_brk

second  dw      0, o_ora, 0, 0, 0, o_ora, o_asl, 0
        dw      0, o_ora, 0, 0, 0, o_ora, o_asl, 0
        dw      0, o_ora, 0, 0, 0, o_ora, o_asl, 0
        dw      0, o_ora, 0, 0, 0, o_ora, o_asl, 0
        dw      0, o_and, 0, 0, o_bit, o_and, o_rol, 0
        dw      0, o_and, 0, 0, o_bit, o_and, o_rol, 0
        dw      0, o_and, 0, 0, 0, o_and, o_rol, 0
        dw      0, o_and, 0, 0, 0, o_and, o_rol, 0
        dw      0, o_eor, 0, 0, 0, o_eor, o_lsr, 0
        dw      0, o_eor, 0, 0, o_jmp, o_eor, o_lsr, 0
        dw      0, o_eor, 0, 0, 0, o_eor, o_lsr, 0
        dw      0, o_eor, 0, 0, 0, o_eor, o_lsr, 0
        dw      0, o_adc, 0, 0, 0, o_adc, o_ror, 0
        dw      0, o_adc, 0, 0, o_jmp, o_adc, o_ror, 0
        dw      0, o_adc, 0, 0, 0, o_adc, o_ror, 0
        dw      0, o_adc, 0, 0, 0, o_adc, o_ror, 0
        dw      0, o_sta, 0, 0, o_sty, o_sta, o_stx, 0
        dw      0, 0, 0, 0, o_sty, o_sta, o_stx, 0
        dw      0, o_sta, 0, 0, o_sty, o_sta, o_stx, 0
        dw      0, o_sta, 0, 0, 0, o_sta, 0, 0
        dw      o_ldy, o_lda, o_ldx, 0, o_ldy, o_lda, o_ldx, 0
        dw      0, o_lda, 0, 0, o_ldy, o_lda, o_ldx, 0
        dw      0, o_lda, 0, 0, o_ldy, o_lda, o_ldx, 0
        dw      0, o_lda, 0, 0, o_ldy, o_lda, o_ldx, 0
        dw      o_cpy, o_cmp, 0, 0, o_cpy, o_cmp, o_dec, 0
        dw      0, o_cmp, 0, 0, o_cpy, o_cmp, o_dec, 0
        dw      0, o_cmp, 0, 0, 0, o_cmp, o_dec, 0
        dw      0, o_cmp, 0, 0, 0, o_cmp, o_dec, 0
        dw      o_cpx, o_sbc, 0, 0, o_cpx, o_sbc, o_inc, 0
        dw      0, o_sbc, 0, 0, o_cpx, o_sbc, o_inc, 0
        dw      0, o_sbc, 0, 0, 0, o_sbc, o_inc, 0
        dw      0, o_sbc, 0, 0, 0, o_sbc, o_inc, 0
dataseg ends

codeseg segment para public 'code'
        assume  cs:codeseg, ds:dataseg
        extrn   bus_read_:near, bus_write_:near
        public  cpu_open_, cpu_reset_, cpu_run_

; void cpu_open(unsigned segment)
cpu_open_ proc near
        mov     bx,sp
        mov     ax,ss:2[bx]
        mov     space,ax
        ret
cpu_open_ endp

; void cpu_reset(void)
cpu_reset_ proc near
        push    es
        mov     es,space
        mov     bx,0FFFCh
        mov     ax,es:[bx]
        mov     pc,ax
        mov     sreg,0FFh
        mov     modes,INTOFF
        pop     es
        ret
cpu_reset_ endp

; void cpu_run(unsigned count)
cpu_run_ proc near
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    es
        mov     bp,4[bp]
        inc     bp
        cld
        mov     es,space
        mov     si,pc
        mov     ah,accum
        mov     cl,xreg
        mov     ch,yreg
        mov     dl,zeroval
        mov     dh,signval
next:
        dec     bp
        jz      stop
        db      26h             ; ES:
        lodsb
        mov     bl,al
        xor     bh,bh
        shl     bx,1
        jmp     word ptr first[bx]
stop:
        mov     pc,si
        mov     accum,ah
        mov     xreg,cl
        mov     yreg,ch
        mov     zeroval,dl
        mov     signval,dh
        pop     es
        pop     di
        pop     si
        pop     bp
        ret
cpu_run_ endp

; Addressing modes

m_imm:  mov     di,si
        inc     si
        jmp     word ptr second[bx]

m_zpx:
        db      26h
        lodsb
        add     al,cl
        jmp     short page0
m_zpy:
        db      26h
        lodsb
        add     al,ch
        jmp     short page0
m_zpg:
        db      26h
        lodsb
page0:  mov     di,ax
        and     di,0FFh
        jmp     word ptr second[bx]

m_abs:  mov     di,es:[si]
        inc     si
        inc     si
        jmp     word ptr second[bx]

m_abx:  mov     di,es:[si]
        inc     si
        inc     si
        mov     al,cl
        jmp     short index
m_aby:  mov     di,es:[si]
        inc     si
        inc     si
        mov     al,ch
index:  push    ax              ; DI += AL
        xor     ah,ah
        add     di,ax
        pop     ax
        jmp     word ptr second[bx]

m_idx:
        db      26h
        lodsb
        add     al,cl
        call    pointer
        jmp     word ptr second[bx]
m_idy:
        db      26h
        lodsb
        call    pointer
        mov     al,ch
        jmp     short index

; JMP (address) does not carry into the high byte of the pointer either.
m_ind:  push    bx
        mov     bx,es:[si]
        mov     al,es:[bx]
        inc     bl
        mov     bh,es:[bx]
        mov     bl,al
        mov     di,bx
        pop     bx
        jmp     word ptr second[bx]

; DI = the word at AL in page 0. The byte after FF is 00.
pointer:
        mov     di,ax
        and     di,0FFh
        cmp     al,0FFh
        je      wraps
        mov     di,es:[di]
        ret
wraps:  push    bx
        mov     bl,es:[di]
        xor     di,di
        mov     bh,es:[di]
        mov     di,bx
        pop     bx
        ret

; AL = the operand at DI. Changes BX.
fetch:  cmp     di,DEVICES
        jae     device
memval: mov     al,es:[di]
        ret
device: cmp     di,DEVEND
        jae     memval
        push    ax
        push    cx
        push    dx
        push    es
        push    di
        call    near ptr bus_read_
        pop     di
        pop     es
        pop     dx
        pop     cx
        pop     bx
        mov     ah,bh
        ret

; Store AL at DI and end the instruction. flagput also sets N and Z.
flagput:
        mov     dl,al
        mov     dh,al
put:    cmp     di,DEVICES
        jae     putdev
        mov     es:[di],al
        jmp     next
putdev: push    ax
        push    cx
        push    dx
        push    es
        xor     ah,ah
        push    ax
        push    di
        call    near ptr bus_write_
        add     sp,4
        pop     es
        pop     dx
        pop     cx
        pop     ax
        jmp     next

; Load, store and transfer

o_lda:  call    fetch
        mov     ah,al
flags:  mov     dl,al           ; Set N and Z from AL.
        mov     dh,al
        jmp     next
o_ldx:  call    fetch
        mov     cl,al
        jmp     short flags
o_ldy:  call    fetch
        mov     ch,al
        jmp     short flags
o_sta:  mov     al,ah
        jmp     short put
o_stx:  mov     al,cl
        jmp     short put
o_sty:  mov     al,ch
        jmp     short put
o_tax:  mov     al,ah
        mov     cl,al
        jmp     short flags
o_tay:  mov     al,ah
        mov     ch,al
        jmp     short flags
o_txa:  mov     al,cl
        mov     ah,al
        jmp     short flags
o_tya:  mov     al,ch
        mov     ah,al
        jmp     short flags
o_tsx:  mov     al,sreg
        mov     cl,al
        jmp     short flags
o_txs:  mov     sreg,cl
        jmp     next
o_pha:  mov     al,ah
        call    push6502
        jmp     next
o_pla:  call    pull6502
        mov     ah,al
        jmp     short flags
o_php:  call    status
        call    push6502
        jmp     next
o_plp:  call    pull6502
        call    unpack
        jmp     next

; Push AL. Changes BX.
push6502:
        mov     bh,1
        mov     bl,sreg
        mov     es:[bx],al
        dec     sreg
        ret

; AL = the top of the stack. Changes BX.
pull6502:
        inc     sreg
        mov     bh,1
        mov     bl,sreg
        mov     al,es:[bx]
        ret

; AL = the status byte with BREAK set.
status: mov     al,dh
        and     al,NEGATIVE
        or      al,modes
        or      al,cflag
        or      al,UNUSED+BREAK
        or      dl,dl
        jnz     nozero
        or      al,ZERO
nozero: cmp     oflag,0
        je      noover
        or      al,VFLAG
noover: ret

; Set the flags from the status byte AL.
unpack: mov     dh,al
        mov     dl,al
        not     dl
        and     dl,ZERO
        mov     bl,al
        and     bl,VFLAG
        mov     oflag,bl
        mov     bl,al
        and     bl,CARRY
        mov     cflag,bl
        and     al,DECIMAL+INTOFF
        mov     modes,al
        ret

; Logic

o_and:  call    fetch
        and     ah,al
        mov     al,ah
        jmp     short flags2
o_ora:  call    fetch
        or      ah,al
        mov     al,ah
        jmp     short flags2
o_eor:  call    fetch
        xor     ah,al
        mov     al,ah
flags2: mov     dl,al
        mov     dh,al
        jmp     next
o_bit:  call    fetch
        mov     dh,al
        mov     dl,al
        and     dl,ah
        and     al,VFLAG
        mov     oflag,al
        jmp     next

; Arithmetic. In decimal mode N, V and Z come from the binary result. Only
; the carry is documented there.

o_adc:  call    fetch
        test    modes,DECIMAL
        jnz     adcdec
        call    addbin
        jmp     next
adcdec: mov     bh,ah
        mov     bl,cflag
        push    bx
        call    addbin          ; Keeps AL.
        pop     bx
        neg     al              ; Adding M is subtracting 99 - M, apart from
        add     al,99h          ; 100. This avoids DAA, which emu2 gets wrong.
        jmp     short decsub

o_sbc:  call    fetch
        test    modes,DECIMAL
        jnz     sbcdec
        not     al
        call    addbin
        jmp     next
sbcdec: mov     bh,ah
        mov     bl,cflag
        push    bx
        not     al
        call    addbin
        pop     bx
        not     al
decsub: xchg    al,bh           ; A - AL, with BH = A and BL = carry
        xor     bl,1            ; Borrow is the opposite of carry.
        shr     bl,1
        sbb     al,bh
        das
        mov     ah,al
        sbb     al,al
        inc     al
        mov     cflag,al
        jmp     next

; AH += AL + carry, with all flags. Keeps AL. Changes BL.
addbin: shr     cflag,1
        adc     ah,al
        mov     bl,0
        mov     oflag,bl
        jno     inrange
        mov     oflag,1
inrange:
        rcl     bl,1
        mov     cflag,bl
        mov     dl,ah
        mov     dh,ah
        ret

o_cmp:  call    fetch
        mov     bl,ah
        jmp     short compare
o_cpx:  call    fetch
        mov     bl,cl
        jmp     short compare
o_cpy:  call    fetch
        mov     bl,ch
compare:
        sub     bl,al
        mov     dl,bl
        mov     dh,bl
        sbb     al,al           ; FF after a borrow, or 0
        inc     al
        mov     cflag,al
        jmp     next

o_inx:  inc     cl
        mov     al,cl
        jmp     short flags3
o_iny:  inc     ch
        mov     al,ch
        jmp     short flags3
o_dex:  dec     cl
        mov     al,cl
        jmp     short flags3
o_dey:  dec     ch
        mov     al,ch
flags3: mov     dl,al
        mov     dh,al
        jmp     next

o_inc:  call    fetch
        inc     al
        jmp     flagput
o_dec:  call    fetch
        dec     al
        jmp     flagput

; Shifts. Each subroutine shifts AL through the carry flag.

o_asl:  call    fetch
        call    left
        jmp     flagput
o_rol:  call    fetch
        call    rolleft
        jmp     flagput
o_lsr:  call    fetch
        call    right
        jmp     flagput
o_ror:  call    fetch
        call    rolright
        jmp     flagput
o_asla: mov     al,ah
        call    left
        mov     ah,al
        jmp     flags3
o_rola: mov     al,ah
        call    rolleft
        mov     ah,al
        jmp     flags3
o_lsra: mov     al,ah
        call    right
        mov     ah,al
        jmp     flags3
o_rora: mov     al,ah
        call    rolright
        mov     ah,al
        jmp     flags3

left:   mov     cflag,0
rolleft:
        shr     cflag,1
        rcl     al,1
        rcl     cflag,1
        ret
right:  mov     cflag,0
rolright:
        shr     cflag,1
        rcr     al,1
        rcl     cflag,1
        ret

; Flags

o_clc:  mov     cflag,0
        jmp     next
o_sec:  mov     cflag,1
        jmp     next
o_cld:  and     modes,INTOFF
        jmp     next
o_sed:  or      modes,DECIMAL
        jmp     next
o_cli:  and     modes,DECIMAL
        jmp     next
o_sei:  or      modes,INTOFF
        jmp     next
o_clv:  mov     oflag,0
o_nop:  jmp     next

; Branches and jumps

o_bpl:  or      dh,dh
        jns     branch
        jmp     short stay
o_bmi:  or      dh,dh
        js      branch
        jmp     short stay
o_bvc:  cmp     oflag,0
        je      branch
        jmp     short stay
o_bvs:  cmp     oflag,0
        jne     branch
        jmp     short stay
o_bcc:  cmp     cflag,0
        je      branch
        jmp     short stay
o_bcs:  cmp     cflag,0
        jne     branch
        jmp     short stay
o_bne:  or      dl,dl
        jnz     branch
        jmp     short stay
o_beq:  or      dl,dl
        jz      branch
stay:   inc     si
        jmp     next
branch:
        db      26h
        lodsb
        mov     di,ax
        cbw
        add     si,ax
        mov     ax,di
        jmp     next

o_jmp:  mov     si,di
        jmp     next

o_jsr:  mov     di,es:[si]
        inc     si              ; The stack holds the return address - 1.
        call    pushpc
        mov     si,di
        jmp     next

o_rts:  call    pullpc
        inc     si
        jmp     next

o_rti:  call    pull6502
        call    unpack
        call    pullpc
        jmp     next

; Undocumented opcodes also land here.
o_brk:  inc     si
        call    pushpc
        call    status
        call    push6502
        or      modes,INTOFF
        mov     bx,0FFFEh
        mov     si,es:[bx]
        jmp     next

pushpc: push    ax
        mov     ax,si
        mov     bh,1
        mov     bl,sreg
        mov     es:[bx],ah
        dec     bl
        mov     es:[bx],al
        dec     bl
        mov     sreg,bl
        pop     ax
        ret

pullpc: push    ax
        mov     bh,1
        mov     bl,sreg
        inc     bl
        mov     al,es:[bx]
        inc     bl
        mov     ah,es:[bx]
        mov     sreg,bl
        mov     si,ax
        pop     ax
        ret
codeseg ends
        end
