// Build the bitmap from a 45-byte wall map. The renderer patches absolute
// operands in RAM as it walks rows and columns. It must finish before the
// display is enabled.

#include "mazedraw.h"
#include "gfx/themes.h"

#pragma code(mazedata)
#pragma data(mazedata)

#include "gfx/mazedraw_tab.h"

#pragma bss(mdbss)
char md_codes[21 * 22];
char md_buf[16];
char md_win[66];
char md_st12[16], md_ct12[16];
char md_enclo[16], md_enchi[16];
char md_kmlo[24], md_kmhi[24], md_kvlo[24], md_kvhi[24];
char md_patlo[32], md_pathi[32];
char md_bt[32];
char mv_srclo, mv_srchi;
char mv_ku, mv_kl, mv_cu, mv_cl, mv_by, mv_ph, mv_c, mv_l0, mv_yy0, mv_h;
char mv_t2, mv_xt;
char mv_rprev, mv_ys1, mv_ys2, mv_prot, mv_bits, mv_bc, mv_zr;
char mv_sclo, mv_schi, mv_colo, mv_cohi, mv_drlo, mv_drhi;
#pragma bss(bss)

// Reserve eight hot variables here. An optional SID player owns $F7 through
// $FE.
#pragma region(zeropage, 0x00e8, 0x00f0, , , { zeropage })
__zeropage char mv_mask, mv_px, mv_dlo, mv_dhi, mv_bx, mv_hbo, mv_n1, mv_t;

#define MD_PLANE 0x6100

static __noinline void md_asm(void)
{
	__asm volatile
	{
		// Use the bitmap as temporary storage for a padded 24 by 22 grid. Set
		// walls first, then unpack the 360 interior cells low bit first.
		lda #1
		ldy #0
.fill:	sta $6100,y
		sta $6200,y
		sta $6300,y
		iny
		bne .fill
		lda #0
		sta $6100 + 41
		sta $6100 + 63
		lda #<(0x6100 + 67)
		sta .u + 1
		lda #>(0x6100 + 67)
		sta .u + 2
		lda mv_srclo
		sta .sm + 1
		lda mv_srchi
		sta .sm + 2
		ldy #0
		ldx #20
.byte:
.sm:	lda $8000,y
		sta mv_bits
		lda #8
		sta mv_bc
.bit:	lsr mv_bits
		bcs .one
		lda #0
.u:		sta $6143
.one:	inc .u + 1
		bne .n1
		inc .u + 2
.n1:	dex
		bne .nw
		lda .u + 1
		clc
		adc #2
		sta .u + 1
		bcc .n2
		inc .u + 2
.n2:	ldx #20
.nw:	dec mv_bc
		bne .bit
		iny
		cpy #45
		bne .byte

		lda #<0x6100
		sta .src + 1
		lda #>0x6100
		sta .src + 2
		lda #<md_codes
		sta .kw + 1
		lda #>md_codes
		sta .kw + 2
		lda #0
		sta mv_zr
		// Slide a three-row window over the wall map. An eight-neighbor mask
		// selects a base tile and a stone pattern for each cell.
.row:	ldy #65
.cp:
.src:	lda $8000,y
		sta md_win,y
		dey
		bpl .cp
		ldy #1
.cell:	lda md_win + 22,y
		beq .store
		iny
		lda md_win + 44,y
		asl
		ora md_win + 22,y
		asl
		ora md_win,y
		asl
		dey
		ora md_win + 44,y
		asl
		ora md_win,y
		asl
		dey
		ora md_win + 44,y
		asl
		ora md_win + 22,y
		asl
		ora md_win,y
		iny
		tax
		lda md_mm2code,x
.store:
.kw:	sta $8000,y
		iny
		cpy #21
		bne .cell
		lda .src + 1
		clc
		adc #22
		sta .src + 1
		bcc .r1
		inc .src + 2
.r1:	lda .kw + 1
		clc
		adc #22
		sta .kw + 1
		bcc .r2
		inc .kw + 2
.r2:	inc mv_zr
		lda mv_zr
		cmp #21
		beq .rowsdone
		jmp .row
		// Patch the shaft, vaults and other fixed features before the bitmap
		// overwrites the temporary grid.
.rowsdone:
		ldy #19
.pa0:	lda md_row0,y
		sta md_codes + 1,y
		dey
		bpl .pa0
		ldy #22 + 4
.pa1:	ldx md_codes,y
		lda md_ntabc,x
		sta md_codes,y
		iny
		cpy #22 + 18
		bne .pa1
		ldx #0
.pt:	lda md_patch,x
		clc
		adc #<md_codes
		sta .pp + 1
		lda md_patch + 1,x
		adc #>md_codes
		sta .pp + 2
		lda md_patch + 2,x
.pp:	sta $8000
		inx
		inx
		inx
		cpx #MD_NPATCH * 3
		bne .pt

		lda #>md_blob
		sta .p1 + 2
		sta .p2 + 2
		sta .sp1 + 2
		sta .sp2 + 2
		lda #>md_buf
		sta .b1 + 2
		sta .b2 + 2
		sta .b1p + 2
		sta .b2p + 2
		lda #0
		sta mv_by
		sta mv_ph
		sta mv_rprev
		sta mv_sclo
		sta mv_colo
		sta mv_drlo
		lda #0x40
		sta mv_schi
		lda #0xd8
		sta mv_cohi
		lda #0x60
		sta mv_drhi
		lda #<md_codes
		sta .cu + 1
		lda #>md_codes
		sta .cu + 2
		lda #<(md_codes + 22)
		sta .cl + 1
		lda #>(md_codes + 22)
		sta .cl + 2
		// One VIC-II block has eight scanlines. A maze tile has ten, so the
		// upper and lower portions repeat every five block rows.
.by:	ldx mv_by
		lda md_blob + 192,x
		cmp mv_rprev
		beq .samer
		sta mv_rprev
		lda .cu + 1
		clc
		adc #22
		sta .cu + 1
		bcc .q1
		inc .cu + 2
.q1:	lda .cl + 1
		clc
		adc #22
		sta .cl + 1
		bcc .samer
		inc .cl + 2
.samer:	lda md_blob + 217,x
		sta mv_yy0
		ldy mv_ph
		lda md_blob,y
		sta mv_n1
		lda md_blob + 5,y
		sta mv_l0
		lda #0
		sta mv_h
		ldx #0
.bt:	lda mv_l0
		clc
		adc mv_h
		sta md_bt + 4,x
		clc
		adc mv_n1
		sta md_bt + 5,x
		lda mv_h
		sta md_bt + 6,x
		clc
		adc #8
		sec
		sbc mv_n1
		sta md_bt + 7,x
		lda mv_yy0
		sec
		sbc md_bt + 4,x
		sta md_bt,x
		lda mv_yy0
		clc
		adc mv_n1
		sec
		sbc mv_h
		sta md_bt + 1,x
		lda #<md_buf
		sec
		sbc md_bt + 4,x
		sta md_bt + 2,x
		lda #<md_buf
		clc
		adc mv_n1
		sec
		sbc mv_h
		sta md_bt + 3,x
		lda #0
		sec
		sbc md_bt + 4,x
		sta md_bt + 8,x
		lda #0
		sbc #0
		sta md_bt + 9,x
		lda mv_n1
		sec
		sbc mv_h
		sta md_bt + 10,x
		lda #0
		sbc #0
		sta md_bt + 11,x
		txa
		clc
		adc #16
		tax
		lda mv_h
		clc
		adc #10
		sta mv_h
		cmp #20
		beq .btx
		jmp .bt
.btx:	lda mv_sclo
		sta .sc + 1
		sta .sc2 + 1
		lda mv_schi
		sta .sc + 2
		sta .sc2 + 2
		lda mv_colo
		sta .co + 1
		sta .co2 + 1
		lda mv_cohi
		sta .co + 2
		sta .co2 + 2
		lda mv_drlo
		sta mv_dlo
		lda mv_drhi
		sta mv_dhi
		lda #32
		sta mv_px
		lda #0
		sta mv_bx
		lda #1
		sta mv_c
		// A column contributes two four-pixel halves. Each half gets its own
		// screen and color RAM values.
.col:	ldy mv_c
.cu:	lda $8000,y
		sta mv_cu
		tax
		lda md_ckey,x
		sta mv_ku
		lda #0
		sta mv_cl
		sta mv_kl
		lda mv_n1
		cmp #8
		bcs .nolow
.cl:	lda $8000,y
		sta mv_cl
		tax
		lda md_ckey,x
		sta mv_kl
.nolow:	lda mv_ku
		ora mv_kl
		bne .nonempty
		jmp .emptycol
.nonempty:
		lda mv_ku
		cmp #255
		bne .nk1
		jmp .slowcol
.nk1:	lda mv_kl
		cmp #255
		bne .nk2
		jmp .slowcol
.nk2:

		ldx mv_ku
		lda md_kmlo,x
		sta .m1 + 1
		lda md_kmhi,x
		sta .m1 + 2
		lda md_kvlo,x
		sta .v1 + 1
		lda md_kvhi,x
		sta .v1 + 2
		lda mv_n1
		cmp #8
		bcs .fb0
		ldx mv_kl
		lda md_kmlo,x
		sta .m2 + 1
		lda md_kmhi,x
		sta .m2 + 2
		lda md_kvlo,x
		sta .v2 + 1
		lda md_kvhi,x
		sta .v2 + 2
.fb0:	lda #0
		sta mv_hbo
		// Ordinary stone goes straight to the bitmap. Apply the per-tile mask
		// and pattern, then translate only the colors that need remapping.
.fb:	ldx mv_hbo
		lda mv_px
		clc
		adc md_bt,x
		sta .p1 + 1
		lda mv_px
		clc
		adc md_bt + 1,x
		sta .p2 + 1
		lda mv_dlo
		clc
		adc md_bt + 8,x
		sta .d1 + 1
		lda mv_dhi
		adc md_bt + 9,x
		sta .d1 + 2
		lda mv_dlo
		clc
		adc md_bt + 10,x
		sta .d2 + 1
		lda mv_dhi
		adc md_bt + 11,x
		sta .d2 + 2
		lda md_bt + 5,x
		sta .ce1 + 1
		lda md_bt + 7,x
		sta .ce2 + 1
		lda #0
		sta mv_mask
		ldy md_bt + 4,x
.fr1:
.p1:	lda $8000,y
.m1:	and $8000,y
.v1:	ora $8000,y
.d1:	sta $8000,y
		tax
		lda md_cm2,x
		ora mv_mask
		sta mv_mask
		iny
.ce1:	cpy #0
		bne .fr1
		lda mv_n1
		cmp #8
		bcs .f2
		ldx mv_hbo
		ldy md_bt + 6,x
.fr2:
.p2:	lda $8000,y
.m2:	and $8000,y
.v2:	ora $8000,y
.d2:	sta $8000,y
		tax
		lda md_cm2,x
		ora mv_mask
		sta mv_mask
		iny
.ce2:	cpy #0
		bne .fr2
.f2:	ldx mv_mask
		lda md_clsof,x
		tax
		ldy mv_bx
		lda md_st12,x
.sc2:	sta $4000,y
		lda md_ct12,x
.co2:	sta $d800,y
		lda md_idc,x
		beq .nofix
		jsr .xlate
.nofix:	inc mv_bx
		lda mv_px
		clc
		adc #32
		cmp #192
		bcc .ad3
		lda #32
.ad3:	sta mv_px
		lda mv_dlo
		clc
		adc #8
		sta mv_dlo
		bcc .ad4
		inc mv_dhi
.ad4:	lda mv_hbo
		eor #16
		sta mv_hbo
		beq .fbx
		jmp .fb
.fbx:	jmp .colnext

		// Blank blocks only need their eight bitmap bytes cleared.
.emptycol:
		lda #0
		sta mv_hbo
.eb:	ldx #MD_EMPTY_CLS
		jsr .scrcol
		lda mv_dlo
		sta .dz + 1
		lda mv_dhi
		sta .dz + 2
		lda #0
		ldx #7
.zl:
.dz:	sta $8000,x
		dex
		bpl .zl
		jsr .advance
		lda mv_hbo
		eor #16
		sta mv_hbo
		bne .eb
		jmp .colnext

		// Special tiles such as the shaft need a shared color selection for
		// both vertical portions. Assemble their patterns in a buffer first.
.slowcol:
		ldx mv_cu
		ldy md_ctile,x
		cpy #255
		beq .tu_no
		lda md_patlo,y
		sta .t1 + 1
		lda md_pathi,y
		sta .t1 + 2
.tu_no:	lda mv_n1
		cmp #8
		bcs .tl_no
		ldx mv_cl
		ldy md_ctile,x
		cpy #255
		beq .tl_no
		lda md_patlo,y
		sta .t2 + 1
		lda md_pathi,y
		sta .t2 + 2
.tl_no:	lda mv_ku
		cmp #255
		beq .su_nomv
		tax
		lda md_kmlo,x
		sta .sm1 + 1
		lda md_kmhi,x
		sta .sm1 + 2
		lda md_kvlo,x
		sta .sv1 + 1
		lda md_kvhi,x
		sta .sv1 + 2
.su_nomv:
		lda mv_n1
		cmp #8
		bcs .sl_nomv
		lda mv_kl
		cmp #255
		beq .sl_nomv
		tax
		lda md_kmlo,x
		sta .sm2 + 1
		lda md_kmhi,x
		sta .sm2 + 2
		lda md_kvlo,x
		sta .sv2 + 1
		lda md_kvhi,x
		sta .sv2 + 2
.sl_nomv:
		lda #0
		sta mv_hbo
.sb:	jsr .setblk
		lda #0
		sta mv_mask
		lda mv_ku
		cmp #255
		bne .s1
		ldy mv_ys1
		jsr .rp1
		lda mv_cu
		cmp #MD_RSV_CODE
		bne .s1
		jsr .rsv1
.s1:	lda mv_n1
		cmp #8
		bcs .s2done
		lda mv_kl
		cmp #255
		bne .s2done
		ldy mv_ys2
		jsr .rp2
		lda mv_cl
		cmp #MD_RSV_CODE
		bne .s2done
		jsr .rsv2
.s2done:
		lda mv_mask
		and #0x70
		sta mv_prot
		lda mv_ku
		cmp #255
		beq .k1done
		ldy mv_ys1
		lda mv_prot
		bne .k1p
		jsr .rs1
		jmp .k1done
.k1p:	jsr .rp1
.k1done:
		lda mv_n1
		cmp #8
		bcs .k2done
		lda mv_kl
		cmp #255
		beq .k2done
		ldy mv_ys2
		lda mv_prot
		bne .k2p
		jsr .rs2
		jmp .k2done
.k2p:	jsr .rp2
.k2done:
		jsr .finish
		jsr .advance
		lda mv_hbo
		eor #16
		sta mv_hbo
		beq .sbx
		jmp .sb
.sbx:
.colnext:
		inc mv_c
		lda mv_c
		cmp #21
		beq .rowend
		jmp .col
.rowend:
		inc mv_by
		inc mv_ph
		lda mv_ph
		cmp #5
		bne .ph_ok
		lda #0
		sta mv_ph
.ph_ok:	lda mv_sclo
		clc
		adc #40
		sta mv_sclo
		bcc .z1
		inc mv_schi
.z1:	lda mv_colo
		clc
		adc #40
		sta mv_colo
		bcc .z2
		inc mv_cohi
.z2:	lda mv_drlo
		clc
		adc #0x40
		sta mv_drlo
		lda mv_drhi
		adc #1
		sta mv_drhi
		lda mv_by
		cmp #25
		beq .done
		jmp .by
.done:	jmp .exit

.setblk:
		ldx mv_hbo
		lda mv_px
		clc
		adc md_bt,x
		sta .sp1 + 1
		lda mv_px
		clc
		adc md_bt + 1,x
		sta .sp2 + 1
		lda md_bt + 2,x
		sta .b1 + 1
		sta .b1p + 1
		lda md_bt + 3,x
		sta .b2 + 1
		sta .b2p + 1
		lda md_bt + 4,x
		sta mv_ys1
		lda md_bt + 5,x
		sta .sce1 + 1
		sta .cf1 + 1
		lda md_bt + 6,x
		sta mv_ys2
		lda md_bt + 7,x
		sta .sce2 + 1
		sta .cf2 + 1
		rts

.rs1:
.sp1:	lda $8000,y
.sm1:	and $8000,y
.sv1:	ora $8000,y
		tax
		lda md_p2i,x
.b1:	sta $8000,y
		tax
		lda md_cm,x
		ora mv_mask
		sta mv_mask
		iny
.sce1:	cpy #0
		bne .rs1
		rts

.rs2:
.sp2:	lda $8000,y
.sm2:	and $8000,y
.sv2:	ora $8000,y
		tax
		lda md_p2i,x
.b2:	sta $8000,y
		tax
		lda md_cm,x
		ora mv_mask
		sta mv_mask
		iny
.sce2:	cpy #0
		bne .rs2
		rts

.rp1:
.t1:	lda $8000,y
.b1p:	sta $8000,y
		tax
		lda md_cm,x
		ora mv_mask
		sta mv_mask
		iny
.cf1:	cpy #0
		bne .rp1
		rts

.rp2:
.t2:	lda $8000,y
.b2p:	sta $8000,y
		tax
		lda md_cm,x
		ora mv_mask
		sta mv_mask
		iny
.cf2:	cpy #0
		bne .rp2
		rts

.rsv1:
		lda #6
		ldx mv_hbo
		beq .ra
		lda #16
.ra:	cmp mv_ys1
		bcc .rx
		cmp .cf1 + 1
		bcs .rx
		lda mv_mask
		ora #0x40
		sta mv_mask
.rx:	rts

.rsv2:
		lda #6
		ldx mv_hbo
		beq .rb
		lda #16
.rb:	cmp mv_ys2
		bcc .ry
		cmp .cf2 + 1
		bcs .ry
		lda mv_mask
		ora #0x40
		sta mv_mask
.ry:	rts

.scrcol:
		ldy mv_bx
		lda md_st12,x
.sc:	sta $4000,y
		lda md_ct12,x
.co:	sta $d800,y
		rts

.finish:
		ldx mv_mask
		lda md_clsof,x
		tax
		jsr .scrcol
		lda md_enclo,x
		sta .e + 1
		lda md_enchi,x
		sta .e + 2
		lda mv_dlo
		sta .d + 1
		lda mv_dhi
		sta .d + 2
		ldx #7
.fl:	ldy md_buf,x
.e:		lda $8000,y
.d:		sta $8000,x
		dex
		bpl .fl
		rts

		// Remap the two-bit pixel values in place for this block's color
		// class.
.xlate:
		ldx mv_dlo
		ldy mv_dhi
		cmp #2
		beq .xt2
		bcs .xt3
		stx .x1r + 1
		stx .x1w + 1
		sty .x1r + 2
		sty .x1w + 2
		ldx #7
.x1l:
.x1r:	lda $8000,x
		sta mv_t
		lsr
		and #0x55
		eor mv_t
.x1w:	sta $8000,x
		dex
		bpl .x1l
		rts
.xt2:	stx .x2r + 1
		stx .x2w + 1
		sty .x2r + 2
		sty .x2w + 2
		ldx #7
.x2l:
.x2r:	lda $8000,x
		sta mv_t
		lsr
		ora mv_t
		and #0x55
		sta mv_t2
		lda mv_t
		sec
		sbc mv_t2
.x2w:	sta $8000,x
		dex
		bpl .x2l
		rts
.xt3:	stx .x3r + 1
		stx .x3w + 1
		sty .x3r + 2
		sty .x3w + 2
		ldx #7
.x3l:
.x3r:	lda $8000,x
		lsr
		and #0x55
.x3w:	sta $8000,x
		dex
		bpl .x3l
		rts

.advance:
		inc mv_bx
		lda mv_px
		clc
		adc #32
		cmp #192
		bcc .ad1
		lda #32
.ad1:	sta mv_px
		lda mv_dlo
		clc
		adc #8
		sta mv_dlo
		bcc .ad2
		inc mv_dhi
.ad2:	rts

.exit:
	}
}

void md_draw(char maze, char pal)
{
	const unsigned char *st = theme_scr[pal];
	const unsigned char *ct = theme_col[pal];
	unsigned a = (unsigned)md_enc;
	for (char i = 0; i < MD_NCLS; i++)
	{
		md_st12[i] = st[i];
		md_ct12[i] = ct[i];
		md_enclo[i] = (char)a;
		md_enchi[i] = (char)(a >> 8);
		a += MD_NPAT;
	}
	unsigned am = (unsigned)md_kM2;
	unsigned av = (unsigned)md_kV2;
	for (char k = 0; k < MD_NKEYS; k++)
	{
		md_kmlo[k] = (char)am;
		md_kmhi[k] = (char)(am >> 8);
		md_kvlo[k] = (char)av;
		md_kvhi[k] = (char)(av >> 8);
		am += 20;
		av += 20;
	}
	unsigned ap = (unsigned)md_pat;
	for (char t = 0; t < MD_NTILES; t++)
	{
		md_patlo[t] = (char)ap;
		md_pathi[t] = (char)(ap >> 8);
		ap += 20;
	}
	unsigned as = (unsigned)md_maps;
	for (char m = 0; m < maze; m++)
		as += 45;
	mv_srclo = (char)as;
	mv_srchi = (char)(as >> 8);
	md_asm();
}
