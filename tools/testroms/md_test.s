| Mega Drive test ROM for Sega Xbox (public domain).
|
| Shows colour bars, a marker that moves one column a frame, the pad's
| buttons (3 and 6 button) as white boxes, and a boot counter kept in
| battery-backed SRAM. Plays a PSG tone: 440 Hz, 880 Hz while A is held.
|
| Build: tools/testroms/build.sh

        .equ    VDP_DATA,  0xC00000
        .equ    VDP_CTRL,  0xC00004
        .equ    PSG,       0xC00011
        .equ    PAD_DATA,  0xA10003
        .equ    PAD_CTRL,  0xA10009
        .equ    VERSION,   0xA10001
        .equ    TMSS,      0xA14000
        .equ    SRAM,      0x200001

        .equ    frames,    0xFF0000      | long: vblank count
        .equ    pad,       0xFF0004      | word: buttons, 1 = pressed
        .equ    boots,     0xFF0006      | word: boot counter from SRAM
        .equ    tone,      0xFF0008      | word: tone playing (0 low, 1 high)

        .text
        .org    0
        .long   0x00FFFE00, start
        .rept   28
        .long   ignore
        .endr
        .long   vblank                    | level 6 (vector 30)
        .long   ignore
        .rept   32
        .long   ignore
        .endr

        .org    0x100
        .ascii  "SEGA MEGA DRIVE "
        .ascii  "(C)TEST 2026.DEC"
        .ascii  "SEGA XBOX TEST                                  "
        .ascii  "SEGA XBOX TEST                                  "
        .ascii  "GM 00000000-00"
        .word   0
        .ascii  "J6              "
        .long   0, 0x1FFFF
        .long   0xFF0000, 0xFFFFFF
        .ascii  "RA"
        .byte   0xF8, 0x20
        .long   0x200001, 0x203FFF
        .ascii  "            "
        .ascii  "                                        "
        .ascii  "JUE             "

        .org    0x200
start:
        move.w  #0x2700, sr
        move.b  VERSION, d0               | TMSS: models from 1 on want 'SEGA'
        andi.b  #0x0F, d0
        beq.s   1f
        move.l  #0x53454741, TMSS
1:
        lea     VDP_CTRL, a0
        lea     VDP_DATA, a1
        lea     vdp_regs(pc), a2
        moveq   #18, d1
2:      move.w  (a2)+, (a0)
        dbra    d1, 2b

        | palette 0: black, 14 colours, white
        move.l  #0xC0000000, (a0)
        lea     palette(pc), a2
        moveq   #15, d1
3:      move.w  (a2)+, (a1)
        dbra    d1, 3b

        | tiles 0-15: tile n is solid colour n
        move.l  #0x40000000, (a0)
        moveq   #0, d2
4:      move.l  d2, d3                    | colour in every nibble
        lsl.l   #4, d3
        or.l    d2, d3
        move.l  d3, d4
        lsl.l   #8, d4
        or.l    d4, d3
        move.l  d3, d4
        swap    d4
        or.l    d4, d3
        moveq   #7, d1
5:      move.l  d3, (a1)
        dbra    d1, 5b
        addq.l  #1, d2
        cmpi.l  #16, d2
        bne.s   4b

        | plane A (64x32 at 0xC000): 40 columns of bars, 28 rows
        move.l  #0x40000003, (a0)
        moveq   #0, d5                    | row
6:      moveq   #0, d6                    | column
7:      move.w  d6, d0
        mulu    #14, d0
        divu    #40, d0
        addq.w  #1, d0                    | colours 1-14
        cmpi.w  #64, d6
        blt.s   8f
        moveq   #0, d0
8:      cmpi.w  #40, d6
        blt.s   9f
        moveq   #0, d0
9:      move.w  d0, (a1)
        addq.w  #1, d6
        cmpi.w  #64, d6
        bne.s   7b
        addq.w  #1, d5
        cmpi.w  #32, d5
        bne.s   6b

        | battery RAM: count boots
        move.b  SRAM, d0
        addq.b  #1, d0
        move.b  d0, SRAM
        andi.w  #0xFF, d0
        move.w  d0, boots

        | pad in port 1 as an output on TH
        move.b  #0x40, PAD_CTRL
        move.b  #0x40, PAD_DATA

        | PSG tone 0 at 440 Hz, loud
        move.w  #0, tone
        bsr     set_tone
        move.b  #0x90, PSG

        move.l  #0, frames
        move.w  #0x2000, sr               | interrupts on

main:
        move.l  frames, d7
1:      cmp.l   frames, d7
        beq.s   1b

        bsr     read_pad
        bsr     draw_status

        | A held: 880 Hz
        moveq   #0, d0
        btst    #6, pad+1
        beq.s   2f
        moveq   #1, d0
2:      cmp.w   tone, d0
        beq.s   main
        move.w  d0, tone
        bsr     set_tone
        bra.s   main

| d0 in tone: 0 = 440 Hz (N 254), 1 = 880 Hz (N 127)
set_tone:
        tst.w   tone
        bne.s   1f
        move.b  #0x8E, PSG
        move.b  #0x0F, PSG
        rts
1:      move.b  #0x8F, PSG
        move.b  #0x07, PSG
        rts

| Reads a 3 or 6 button pad. pad bits (1 = pressed):
| 0 up 1 down 2 left 3 right 4 B 5 C 6 A 7 Start 8 Z 9 Y 10 X 11 Mode
read_pad:
        lea     PAD_DATA, a2
        moveq   #0, d0
        move.b  #0x40, (a2)               | TH high: C B R L D U
        nop
        nop
        move.b  (a2), d1
        not.b   d1
        andi.w  #0x3F, d1
        move.b  #0x00, (a2)               | TH low: Start A 0 0 D U
        nop
        nop
        move.b  (a2), d2
        not.b   d2
        andi.w  #0x30, d2
        lsl.w   #2, d2
        or.w    d2, d1
        move.b  #0x40, (a2)
        nop
        nop
        move.b  #0x00, (a2)
        nop
        nop
        move.b  #0x40, (a2)
        nop
        nop
        move.b  #0x00, (a2)               | 6 button: low nibble reads 0
        nop
        nop
        move.b  (a2), d2
        andi.b  #0x0F, d2
        bne.s   1f
        move.b  #0x40, (a2)               | Mode X Y Z
        nop
        nop
        move.b  (a2), d2
        not.b   d2
        andi.w  #0x0F, d2
        lsl.w   #8, d2
        or.w    d2, d1
1:      move.b  #0x40, (a2)
        move.w  d1, pad
        rts

| Row 2: twelve boxes for the buttons. Row 4: the moving marker.
| Row 6: one box per boot (up to 40).
draw_status:
        lea     VDP_CTRL, a0
        lea     VDP_DATA, a1
        move.l  #0x40000003 + (((2 * 64 + 2) * 2) << 16), (a0)
        move.w  pad, d1
        moveq   #11, d2
1:      moveq   #0, d0
        lsr.w   #1, d1
        bcc.s   2f
        moveq   #15, d0
2:      move.w  d0, (a1)
        move.w  #0, (a1)                  | gap
        dbra    d2, 1b

        move.l  #0x40000003 + (((4 * 64) * 2) << 16), (a0)
        move.l  frames, d1
        divu    #40, d1
        swap    d1                        | frame mod 40
        moveq   #39, d2
        moveq   #0, d3
3:      moveq   #0, d0
        cmp.w   d1, d3
        bne.s   4f
        moveq   #15, d0
4:      move.w  d0, (a1)
        addq.w  #1, d3
        dbra    d2, 3b

        move.l  #0x40000003 + (((6 * 64) * 2) << 16), (a0)
        move.w  boots, d1
        moveq   #39, d2
        moveq   #0, d3
5:      moveq   #0, d0
        cmp.w   d1, d3
        bge.s   6f
        moveq   #15, d0
6:      move.w  d0, (a1)
        addq.w  #1, d3
        dbra    d2, 5b
        rts

vblank:
        addq.l  #1, frames
ignore:
        rte

vdp_regs:
        .word   0x8004, 0x8174, 0x8230, 0x8334, 0x8407, 0x856C, 0x8600, 0x8700
        .word   0x8800, 0x8900, 0x8AFF, 0x8B00, 0x8C81, 0x8D3F, 0x8E00, 0x8F02
        .word   0x9001, 0x9100, 0x9200
palette:
        .word   0x000, 0x00E, 0x04E, 0x08E, 0x0CE, 0x0E8, 0x0E4, 0x0E0
        .word   0x4E0, 0x8E0, 0xE80, 0xE40, 0xE00, 0xE0E, 0x888, 0xEEE
