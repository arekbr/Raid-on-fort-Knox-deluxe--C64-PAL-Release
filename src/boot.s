; BOOT installs the disk loader, relocates the stub below BASIC and loads GAME
; by name. Both programs have a BASIC SYS entry at $080D.

.include "loadersymbols-c64.inc"
.include "game.inc"
RESIDENT_ADDR = $0334
STASH_ADDR    = $FC00
LOAD_STATUS   = $02A7
GAME_ENTRY    = 2061
ZPSRC         = $FB
ZPDST         = $FD

.export boot_start, boot_after_copy, stub, fail_show, stub_fail, stub_loaded, stub_rti
.import __STUB_LOAD__, __STUB_RUN__, __STUB_SIZE__
.import __CHECK_LOAD__, __CHECK_RUN__, __CHECK_SIZE__
.import __RESIDENT_LOAD__, __RESIDENT_SIZE__

.segment "LOADADDR"
        .word   $0801

.segment "BASIC"
        .word   @next
        .word   10
        .byte   $9e, "2061", 0
@next:  .word   0

.segment "CODE"
boot_start:
        sei
        lda     #$37
        sta     $01
        lda     $ba
        bne     :+
        lda     #8
        sta     $ba
:       lda     #0
        sta     $d015
        sta     $d011
        ldx     #24
:       sta     $d400,x
        dex
        bpl     :-

        lda     #$7f
        sta     $dc0d
        sta     $dd0d
        lda     $dc0d
        lda     $dd0d
        lda     #0
        sta     $d01a

        ; Set the RAM vector used while KERNAL is
        ; banked out.
        lda     #<stub_rti
        sta     $fffa
        lda     #>stub_rti
        sta     $fffb
        ; The installer chooses the drive code or the
        ; KERNAL fallback.
        jsr     install
        php
        sta     LOAD_STATUS + 0
        stx     LOAD_STATUS + 1
        pla
        and     #1
        sta     LOAD_STATUS + 2
        bne     install_fail

        jsr     copy_resident
boot_after_copy:
        nop
        ldx     #stub_size - 1
:       lda     __STUB_LOAD__,x
        sta     __STUB_RUN__,x
        dex
        bpl     :-
        ; The packed game ends below $C000. Its unpacker reclaims this
        ; workspace only after the checksum passes.
        ldx     #0
:       lda     __CHECK_LOAD__,x
        sta     __CHECK_RUN__,x
        lda     __CHECK_LOAD__ + $100,x
        sta     __CHECK_RUN__ + $100,x
        lda     __CHECK_LOAD__ + $200,x
        sta     __CHECK_RUN__ + $200,x
        inx
        bne     :-
        ; Never accept the last byte left behind by a previous load.
        lda     #END_MARKER
        sta     GAME_END - 1
        jmp     __STUB_RUN__

install_fail:
        jmp     fail_show

; Make both copies from the installed image. The low copy services the load.
; The second copy sits under KERNAL.
copy_resident:
        lda     #<__RESIDENT_LOAD__
        sta     ZPSRC
        lda     #>__RESIDENT_LOAD__
        sta     ZPSRC+1
        lda     #<RESIDENT_ADDR
        sta     ZPDST
        lda     #>RESIDENT_ADDR
        sta     ZPDST+1
        jsr     copy_block
        lda     #<__RESIDENT_LOAD__
        sta     ZPSRC
        lda     #>__RESIDENT_LOAD__
        sta     ZPSRC+1
        lda     #<STASH_ADDR
        sta     ZPDST
        lda     #>STASH_ADDR
        sta     ZPDST+1
copy_block:
        ldy     #0
        ldx     #>__RESIDENT_SIZE__
        beq     @tail
@page:  lda     (ZPSRC),y
        sta     (ZPDST),y
        iny
        bne     @page
        inc     ZPSRC+1
        inc     ZPDST+1
        dex
        bne     @page
@tail:  ldx     #<__RESIDENT_SIZE__
        beq     @done
@byte:  lda     (ZPSRC),y
        sta     (ZPDST),y
        iny
        dex
        bne     @byte
@done:  rts

fail_show:
        lda     #$37
        sta     $01
        lda     #3
        sta     $dd00
        lda     #$15
        sta     $d018
        lda     #$1b
        sta     $d011
        lda     #2
        sta     $d020
        ldx     #msg_len - 1
:       lda     msg,x
        sta     $0400 + 40*20,x
        dex
        bpl     :-
        lda     #$81
        sta     $dc0d
        cli
        jmp     $a474

msg:    .byte 2, 15, 15, 20, 58, 32, 9, 14, 19, 20, 1, 12, 12, 32, 5, 18, 18, 15, 18
msg_len = * - msg

		; The second load overwrites BOOT. Keep the whole stub below the
		; decompressor table at $0250.
.segment "STUB"
stub:
        sei
        lda     #$35
        sta     $01
        clc
        ldx     #<gamename
        ldy     #>gamename
        jsr     loadraw
        bcs     stub_fail
        jsr     check_game
        bne     stub_fail
stub_loaded:
        lda     #$37
        sta     $01
        jmp     GAME_ENTRY
stub_rti:
        rti
; Restore the text screen even if no valid GAME file was read.
stub_fail:
        lda     #$37
        sta     $01
        lda     #3
        sta     $dd00
        lda     #$15
        sta     $d018
        lda     #$1b
        sta     $d011
        ldx     #fmsg_len - 1
:       lda     fmsg,x
        sta     $0400 + 40*20,x
        dex
        bpl     :-
        lda     #$81
        sta     $dc0d
        cli
        jmp     $a474
gamename: .byte "GAME", 0
fmsg:   .byte 14, 15, 32, 7, 1, 13, 5
fmsg_len = * - fmsg
stub_size = * - stub

.segment "CHECK"
.export check_game
.assert __CHECK_SIZE__ = $0300, lderror, "Unexpected verification code size"
.assert stub_size <= $50, error, "Stub overlaps the decompression table"

; CRC-16/XMODEM over the exact payload at $0801. The load address on disk
; is consumed by the loader. ZPDST holds the remainder, low byte first.
check_game:
        lda     #0
        sta     ZPSRC
        sta     ZPDST
        sta     ZPDST+1
        lda     #$08
        sta     ZPSRC+1
        ldy     #1
@byte:  lda     (ZPSRC),y
        eor     ZPDST+1
        tax
        lda     crc_hi,x
        eor     ZPDST
        sta     ZPDST+1
        lda     crc_lo,x
        sta     ZPDST
        iny
        bne     :+
        inc     ZPSRC+1
:       cpy     #<GAME_END
        bne     @byte
        lda     ZPSRC+1
        cmp     #>GAME_END
        bne     @byte
        lda     ZPDST
        cmp     #<GAME_CRC
        bne     @bad
        lda     ZPDST+1
        cmp     #>GAME_CRC
        beq     @done
@bad:   ldx     #fmsg_len - 1
:       lda     badmsg,x
        sta     fmsg,x
        dex
        bpl     :-
        ; X is now $FF, so Z is clear and the stub takes the error path.
@done:  rts

badmsg: .byte   2, 1, 4, 32, 16, 18, 7  ; BAD PRG
        .res    256 - (* - check_game), 0
crc_lo: .incbin "crc.bin", 0, 256
crc_hi: .incbin "crc.bin", 256, 256

.segment "RESIDENT"
        .incbin "loader-c64.prg", 2

.segment "INSTALL"
        .incbin "install-c64.prg", 2
