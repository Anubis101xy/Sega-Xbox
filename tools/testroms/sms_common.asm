; Master System / Game Gear test ROM for Sega Xbox (public domain).
; Included by sms_test.asm (GG equ 0) and gg_test.asm (GG equ 1).
;
; Colour bars, a marker that moves one column a frame, the pad's buttons
; as white boxes, a boot counter in cartridge RAM, a pause (NMI) counter.
; PSG tone: 440 Hz, 880 Hz while button 1 is held.

VDP_DATA:  equ 0xBE
VDP_CTRL:  equ 0xBF
PSG:       equ 0x7F
PAD:       equ 0xDC

frames:    equ 0xC000         ; byte: vblank count
pad:       equ 0xC001         ; byte: buttons, 1 = pressed (bit 6 = GG start)
boots:     equ 0xC002         ; byte: boot counter from cartridge RAM
tone:      equ 0xC003
pauses:    equ 0xC004
column:    equ 0xC005

if GG
LEFT:      equ 6              ; the Game Gear shows columns 6-25, rows 3-20
TOP:       equ 3
WIDTH:     equ 20
else
LEFT:      equ 0
TOP:       equ 0
WIDTH:     equ 32
endif

        org 0               ; z80asm's org doesn't pad: defs fills the gaps
        di
        im 1
        ld sp, 0xDFF0
        jp start

        defs 0x38 - $, 0
        push af
        in a, (VDP_CTRL)
        ld a, (frames)
        inc a
        ld (frames), a
        pop af
        ei
        reti

        defs 0x66 - $, 0
        push af
        ld a, (pauses)
        inc a
        ld (pauses), a
        pop af
        retn

start:
        ld hl, vdp_regs
        ld b, 11
        ld c, 0x80
regs:   ld a, (hl)
        out (VDP_CTRL), a
        ld a, c
        out (VDP_CTRL), a
        inc hl
        inc c
        djnz regs

        ; palette
        xor a
        out (VDP_CTRL), a
        ld a, 0xC0
        out (VDP_CTRL), a
        ld hl, palette
if GG
        ld b, 32
else
        ld b, 16
endif
pal:    ld a, (hl)
        out (VDP_DATA), a
        inc hl
        djnz pal

        ; tiles 0-15: tile n is solid colour n
        xor a
        out (VDP_CTRL), a
        ld a, 0x40
        out (VDP_CTRL), a
        ld d, 0                 ; colour
tile:   ld e, 8                 ; rows
trow:   ld a, d
        ld b, 4
tplane: rrca                    ; bit 0 of the colour for this plane ...
        push af
        ld a, 0
        jr nc, tzero
        ld a, 0xFF
tzero:  out (VDP_DATA), a
        pop af
        djnz tplane
        dec e
        jr nz, trow
        inc d
        ld a, d
        cp 16
        jr nz, tile

        ; no sprites: 0xD0 ends the sprite table at 0x3F00
        xor a
        out (VDP_CTRL), a
        ld a, 0x7F
        out (VDP_CTRL), a
        ld a, 0xD0
        out (VDP_DATA), a

        ; name table at 0x3800: bars in the visible columns, black elsewhere
        xor a
        out (VDP_CTRL), a
        ld a, 0x78
        out (VDP_CTRL), a
        ld d, 0                 ; row
nrow:   ld e, 0                 ; column
ncol:   ld a, e
        sub LEFT
        jr c, nblack
        cp WIDTH
        jr nc, nblack
        ; colour 1 + column * 14 / WIDTH
        ld h, 0
        ld l, a
        ld b, h
        ld c, l
        add hl, hl
        add hl, hl
        add hl, hl
        add hl, bc
        add hl, bc
        add hl, bc
        add hl, bc
        add hl, bc
        add hl, bc              ; * 14
        ld c, WIDTH
        call div_hl_c
        inc a
        jr nout
nblack: xor a
nout:   out (VDP_DATA), a
        xor a
        out (VDP_DATA), a
        inc e
        ld a, e
        cp 32
        jr nz, ncol
        inc d
        ld a, d
        cp 28
        jr nz, nrow

        ; cartridge RAM: count boots
        ld a, 0x08
        ld (0xFFFC), a
        ld a, (0x8000)
        inc a
        ld (0x8000), a
        ld (boots), a
        xor a
        ld (0xFFFC), a

        xor a
        ld (frames), a
        ld (tone), a
        ld (pauses), a
        ld (column), a
        call set_tone
        ld a, 0x90              ; tone 0 volume: loud
        out (PSG), a
        ei

main:   ld a, (frames)
        ld b, a
wait:   ld a, (frames)
        cp b
        jr z, wait

        ; pad: bits 0 up 1 down 2 left 3 right 4 button 1 5 button 2
        in a, (PAD)
        cpl
        and 0x3F
        ld b, a
if GG
        in a, (0x00)            ; Game Gear start button: port 0 bit 7, low = pressed
        cpl
        and 0x80
        rrca
        or b
        ld b, a
endif
        ld a, b
        ld (pad), a

        call draw_status

        ld a, (pad)
        and 0x10
        jr z, low
        ld a, 1
low:    ld b, a
        ld a, (tone)
        cp b
        jr z, main
        ld a, b
        ld (tone), a
        call set_tone
        jr main

set_tone:
        ld a, (tone)
        or a
        jr nz, high
        ld a, 0x8E              ; N 254: 440 Hz
        out (PSG), a
        ld a, 0x0F
        out (PSG), a
        ret
high:   ld a, 0x8F              ; N 127: 880 Hz
        out (PSG), a
        ld a, 0x07
        out (PSG), a
        ret

; Sets the VDP to write name table entry (row d, column e).
vram_at:
        ld h, 0
        ld l, d
        add hl, hl
        add hl, hl
        add hl, hl
        add hl, hl
        add hl, hl              ; row * 32
        ld b, 0
        ld c, e
        add hl, bc
        add hl, hl              ; * 2 bytes
        ld bc, 0x7800           ; 0x3800 | write
        add hl, bc
        ld a, l
        out (VDP_CTRL), a
        ld a, h
        out (VDP_CTRL), a
        ret

; Writes tile a to the next name table entry.
put:    out (VDP_DATA), a
        push af
        xor a
        out (VDP_DATA), a
        pop af
        ret

; Row TOP+2: buttons. Row TOP+4: moving marker. Row TOP+6: one box per boot.
; Row TOP+8: one box per pause press.
draw_status:
        ld d, TOP + 2
        ld e, LEFT + 1
        call vram_at
        ld a, (pad)
        ld c, a
        ld b, 7
btn:    xor a
        rr c
        jr nc, btn0
        ld a, 15
btn0:   call put
        xor a
        call put
        djnz btn

        ld d, TOP + 4
        ld e, LEFT
        call vram_at
        ld a, (column)
        inc a
        cp WIDTH
        jr c, colok
        xor a
colok:  ld (column), a
        ld c, a
        ld b, WIDTH
        ld e, 0
mark:   xor a
        ld a, e
        cp c
        ld a, 0
        jr nz, mark0
        ld a, 15
mark0:  call put
        inc e
        djnz mark

        ld d, TOP + 6
        ld e, LEFT
        call vram_at
        ld a, (boots)
        call bar

        ld d, TOP + 8
        ld e, LEFT
        call vram_at
        ld a, (pauses)
        call bar
        ret

; WIDTH boxes, the first a of them white.
bar:    ld c, a
        ld b, WIDTH
        ld e, 0
bar1:   ld a, e
        cp c
        ld a, 0
        jr nc, bar0
        ld a, 15
bar0:   call put
        inc e
        djnz bar1
        ret

; a = hl / c (hl < 256 * c)
div_hl_c:
        xor a
        ld b, 16
div1:   add hl, hl
        rla
        jr c, div2
        cp c
        jr c, div3
div2:   sub c
        inc l
div3:   djnz div1
        ld a, l
        ret

vdp_regs:
        defb 0x06, 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFB, 0x00, 0x00, 0x00, 0xFF

palette:
if GG
        ; 12-bit: GGGGRRRR, ----BBBB
        defb 0x00, 0x00,  0x0F, 0x00,  0x4F, 0x00,  0x8F, 0x00
        defb 0xCF, 0x00,  0xF8, 0x00,  0xF4, 0x00,  0xF0, 0x00
        defb 0xF0, 0x04,  0xF0, 0x08,  0x80, 0x0F,  0x40, 0x0F
        defb 0x00, 0x0F,  0x0F, 0x0F,  0x88, 0x08,  0xFF, 0x0F
else
        ; --BBGGRR
        defb 0x00, 0x03, 0x07, 0x0B, 0x0F, 0x0E, 0x0D, 0x0C
        defb 0x1C, 0x2C, 0x38, 0x34, 0x30, 0x33, 0x15, 0x3F
endif

        defs 0x7FF0 - $, 0xFF
        defm "TMR SEGA"
        defb 0, 0, 0, 0, 0, 0, 0
if GG
        defb 0x7E               ; Game Gear international, 64K
else
        defb 0x4E               ; Master System export, 64K
endif
