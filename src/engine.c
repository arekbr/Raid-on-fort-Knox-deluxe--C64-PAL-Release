// PAL raster chain. The same eight sprites draw the upper status strip, the
// moving actors and the lower status strip in three successive screen regions.

#include "engine.h"
#include <oscar.h>
#include "gfx/themes.h"
#include "gfx/gold.h"
#include "gfx/sprite_ids.h"
#include "mazedraw.h"

#define IRQ_BOT_LINE 246

#pragma data(sprdata)
__export const char sprites_bin[3840] = {
#embed "sprites.bin"
};

#pragma data(mdblob)
#include "gfx/mazedraw_blob.h"

#pragma data(mazedata)
__export const char gold_bin[180] = {
#embed "gfx/gold.bin"
};
#pragma data(data)

#pragma bss(stripbss)
char strip_top[512];
char strip_bot[512];
#pragma bss(bss)

#pragma align(spr_x, 16)
#pragma align(spr_y, 16)
#pragma align(spr_ptr, 16)
#pragma align(spr_col, 16)
volatile char spr_x[16];
volatile char spr_y[16];
volatile char spr_ptr[16];
volatile char spr_col[16];
volatile char spr_msb[2];
volatile char front;
volatile char disp_front;

volatile char strip_col_top[8] = {1, 1, 1, 1, 1, 1, 1, 1};
volatile char strip_col_bot[8] = {7, 7, 7, 7, 7, 7, 7, 7};

volatile char lamp_tab[8] = {0, 9, 2, 10, 10, 2, 9, 0};
volatile char lamp_ph;
volatile char lamp_act;
volatile char lamp_block = 1;
volatile char border_override = 0xff;
volatile char lamp_base;
extern volatile char rn_mode;
extern volatile char rn_dying;

volatile char frame_lo;
volatile char frame_hi;
volatile char sample_jiffy;
volatile char sample_frac;
volatile char pub_pending;
volatile char lost_pub;
volatile char lost_pub_hi;

volatile char act_end_line;
volatile char act_end_max;
volatile char bot_restore_line;
volatile char bot_restore_min = 255;
volatile char bot_restore_max;
volatile char bot_strip_line;
volatile char bot_strip_max;
volatile char bot_exit_max;
volatile char bot_exit_wrap;
volatile char idle_lo;
volatile char idle_mid;
volatile char idle_hi;
volatile char level_frames;
volatile char lzo_frames;
volatile char fill_frames;

volatile char d011_open = 0x23;
volatile char d011_norm = 0x2b;

volatile char kb_mask;
volatile char kb_bits;
volatile char kb_idx;

#include "sound.h"

void *irq_top_vec;

// Enter at line 246. Mask the timer interrupt while switching RSEL at 248 and
// restoring it at 252. Then scan the keyboard and advance the SID once.
__asm irq_bot
{
		pha
		txa
		pha
		tya
		pha

		lda #$01
		sta $dd0d
.w248:	lda $d012
		cmp #248
		bcs .rsel
		cmp #246
		bcs .w248
.rsel:
		lda d011_open
		sta $d011
		lda #1
		sta $d019
		ldx #254
		stx $d001
		stx $d003
		stx $d005
		stx $d007
		stx $d009
		stx $d00b
		stx $d00d
		stx $d00f
		lda #24
		sta $d000
		lda #72
		sta $d002
		lda #120
		sta $d004
		lda #168
		sta $d006
		lda #216
		sta $d008
		lda #8
		sta $d00a
		lda #56
		sta $d00c
		lda #104
		sta $d00e
		lda #$e0
		sta $d010
		lda #0
		sta $d01c
		lda #$ff
		sta $d01d
		lda strip_col_bot+0
		sta $d027
		lda strip_col_bot+1
		sta $d028
		lda strip_col_bot+2
		sta $d029
		lda strip_col_bot+3
		sta $d02a
		lda strip_col_bot+4
		sta $d02b
		lda strip_col_bot+5
		sta $d02c
		lda strip_col_bot+6
		sta $d02d
		lda strip_col_bot+7
		sta $d02e
		ldx #120
		stx $43f8
		inx
		stx $43f9
		inx
		stx $43fa
		inx
		stx $43fb
		inx
		stx $43fc
		inx
		stx $43fd
		inx
		stx $43fe
		inx
		stx $43ff
		lda $d012
		sta bot_strip_line
		cmp bot_strip_max
		bcc .nosm
		sta bot_strip_max
.nosm:

.w252:	lda $d012
		cmp #252
		bcs .go
		cmp #248
		bcs .w252
.go:
		lda d011_norm
		sta $d011
		lda #$81
		sta $dd0d
		lda $d012
		sta bot_restore_line
		cmp bot_restore_max
		bcc .nomx
		sta bot_restore_max
.nomx:	lda bot_restore_line
		cmp bot_restore_min
		bcs .nomn
		sta bot_restore_min
.nomn:
		lda lamp_act
		beq .nolamp
		lda border_override
		cmp #$ff
		bne .bov
		lda lamp_base
.bov:	sta $d020
.nolamp:

		ldy #64
		ldx #0
		lda #$fe
		sta kb_mask
.col:	lda kb_mask
		sta $dc00
.rd:		lda $dc01
		cmp $dc01
		bne .rd
		eor #$ff
		beq .nextc
		sta kb_bits
		stx kb_idx
.bit:	lsr kb_bits
		bcc .nb
		ldy kb_idx
.nb:		inc kb_idx
		lda kb_bits
		bne .bit
.nextc:	txa
		clc
		adc #8
		tax
		sec
		rol kb_mask
		cpx #64
		bne .col
		sty keycode
		lda #$ff
		sta $dc00

		lda demo_on
		beq .demo_done
		lda $dc00
		and #$1f
		cmp #$1f
		bne .demo_real
		cpy #64
		bne .demo_real
		lda demo_joy
		sta $dc00
		jmp .demo_done
.demo_real:
		cpy #4
		beq .demo_start
		lda $dc00
		and #$10
		bne .demo_nofire
.demo_start:
		lda #1
		sta demo_fire
.demo_nofire:
		lda #1
		sta demo_abort
		lda #$ff
		sta demo_joy
.demo_done:
		jsr sound_frame

		lda $d012
		ldx $d011
		bpl .exlo
		cmp bot_exit_max
		bcc .exdone
		sta bot_exit_max
		bcs .exdone
.exlo:	cmp #248
		bcs .exdone
		inc bot_exit_wrap
.exdone:
		lda #8
		sta $d012
		lda irq_top_vec
		sta $fffe
		lda irq_top_vec+1
		sta $ffff
		pla
		tay
		pla
		tax
		pla
		rti
}

// At line 43 the top strip has finished. Latch all eight actors from a single
// published buffer and sample the simulation clock for the next frame.
__asm irq_act
{
		pha
		txa
		pha
		tya
		pha
		lda #1
		sta $d019
		ldx front
		stx disp_front
		lda #0
		sta pub_pending
		lda spr_y+0, x
		sta $d001
		lda spr_y+1, x
		sta $d003
		lda spr_y+2, x
		sta $d005
		lda spr_y+3, x
		sta $d007
		lda spr_y+4, x
		sta $d009
		lda spr_y+5, x
		sta $d00b
		lda spr_y+6, x
		sta $d00d
		lda spr_y+7, x
		sta $d00f
		lda spr_x+0, x
		sta $d000
		lda spr_x+1, x
		sta $d002
		lda spr_x+2, x
		sta $d004
		lda spr_x+3, x
		sta $d006
		lda spr_x+4, x
		sta $d008
		lda spr_x+5, x
		sta $d00a
		lda spr_x+6, x
		sta $d00c
		lda spr_x+7, x
		sta $d00e
		txa
		lsr
		lsr
		lsr
		tay
		lda spr_msb, y
		sta $d010
		lda spr_col+0, x
		sta $d027
		lda spr_col+1, x
		sta $d028
		lda spr_col+2, x
		sta $d029
		lda spr_col+3, x
		sta $d02a
		lda spr_col+4, x
		sta $d02b
		lda spr_col+5, x
		sta $d02c
		lda spr_col+6, x
		sta $d02d
		lda spr_col+7, x
		sta $d02e
		lda #0
		sta $d01d
		lda #$ff
		sta $d01c
		lda #SPR_COL_MULTI1
		sta $d025
		lda #SPR_COL_MULTI2
		sta $d026
		lda spr_ptr+0, x
		sta $43f8
		lda spr_ptr+1, x
		sta $43f9
		lda spr_ptr+2, x
		sta $43fa
		lda spr_ptr+3, x
		sta $43fb
		lda spr_ptr+4, x
		sta $43fc
		lda spr_ptr+5, x
		sta $43fd
		lda spr_ptr+6, x
		sta $43fe
		lda spr_ptr+7, x
		sta $43ff

		lda $d012
		sta act_end_line
		cmp act_end_max
		bcc .nomax
		sta act_end_max
.nomax:

		// Retry if a timer tick lands between the jiffy and counter reads.
.retry:
		lda jiffy
		ldx $dd05
		cmp jiffy
		bne .retry
		cpx #$40
		bcc .fine
		ldy #12
.wt:		dey
		bne .wt
		jmp .retry
.fine:	sta sample_jiffy
		txa
		eor #$ff
		clc
		adc #$41
		lsr
		lsr
		lsr
		cmp #8
		bcc .store
		lda #7
.store:	sta sample_frac
		inc frame_lo
		bne .nocar
		inc frame_hi
.nocar:

		lda band_on
		beq .bnorm
		lda #$01
		sta $dd0d
		lda #0
		sta tb_i
		lda tb_a
		sta $d012
		lda tb_b
		sta tb_bline
		lda band_a_vec
		sta $fffe
		lda band_a_vec+1
		sta $ffff
		jmp .bdone
.bnorm:	lda #IRQ_BOT_LINE
		sta $d012
		lda #<irq_bot
		sta $fffe
		lda #>irq_bot
		sta $ffff
.bdone:	pla
		tay
		pla
		tax
		pla
		rti
}

// The second title interrupt returns through the saved stack of the first one.
// Keep the delay to the background color write cycle accurate.
__asm irq_band_b
{
		txs
		ldx tb_i
		lda tb_col, x
		ldy tb_dly, x
.dl:	dey
		bne .dl
		sta $d021
		lda #1
		sta $d019
		inc tb_i
		ldx tb_i
		cpx tb_n
		bcs .last
		lda tb_a, x
		sta $d012
		lda tb_b, x
		sta tb_bline
		lda band_a_vec
		sta $fffe
		lda band_a_vec+1
		sta $ffff
		jmp .out
.last:	lda #$81
		sta $dd0d
		lda #248
		sta $d012
		lda #<irq_bot
		sta $fffe
		lda #>irq_bot
		sta $ffff
.out:	pla
		tay
		pla
		tax
		pla
		rti
}

// Arm the next interrupt and absorb entry jitter in a sequence of NOPs.
__asm irq_band_a
{
		pha
		lda tb_bline
		sta $d012
		lda #<irq_band_b
		sta $fffe
		lda #>irq_band_b
		sta $ffff
		lda #1
		sta $d019
		txa
		pha
		tya
		pha
		tsx
		cli
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop

		sei
		lda #$81
		sta $dd0d
		lda #1
		sta $d019
		lda #248
		sta $d012
		lda #<irq_bot
		sta $fffe
		lda #>irq_bot
		sta $ffff
		pla
		tay
		pla
		tax
		pla
		rti
}

// Line 8 prepares the upper strip. Its eight expanded sprites span the width
// of the display.
__asm irq_top
{
		pha
		txa
		pha
		tya
		pha
		lda #1
		sta $d019
		ldx #27
		stx $d001
		stx $d003
		stx $d005
		stx $d007
		stx $d009
		stx $d00b
		stx $d00d
		stx $d00f
		lda #24
		sta $d000
		lda #72
		sta $d002
		lda #120
		sta $d004
		lda #168
		sta $d006
		lda #216
		sta $d008
		lda #8
		sta $d00a
		lda #56
		sta $d00c
		lda #104
		sta $d00e
		lda #$e0
		sta $d010
		lda #0
		sta $d01c
		lda #$ff
		sta $d01d
		lda strip_col_top+0
		sta $d027
		lda strip_col_top+1
		sta $d028
		lda strip_col_top+2
		sta $d029
		lda strip_col_top+3
		sta $d02a
		lda strip_col_top+4
		sta $d02b
		lda strip_col_top+5
		sta $d02c
		lda strip_col_top+6
		sta $d02d
		lda strip_col_top+7
		sta $d02e
		ldx #112
		stx $43f8
		inx
		stx $43f9
		inx
		stx $43fa
		inx
		stx $43fb
		inx
		stx $43fc
		inx
		stx $43fd
		inx
		stx $43fe
		inx
		stx $43ff

		lda border_override
		cmp #$ff
		beq .lnorm
		sta $d020
		lda #1
		sta lamp_act
		bne .ldone
.lnorm:

		lda rn_mode
		beq .loff
		lda rn_dying
		bne .loff
		lda lamp_block
		bne .loff
		lda gspeed
		cmp #1
		bne .loff
		inc lamp_ph
		lda lamp_ph
		lsr
		lsr
		and #7
		tax
		lda lamp_tab, x
		sta $d020
		lda #1
		sta lamp_act
		bne .ldone
.loff:	lda lamp_act
		beq .lz
		lda lamp_base
		sta $d020
.lz:	lda #0
		sta lamp_act
		sta lamp_ph
.ldone:
		lda #43
		sta $d012
		lda #<irq_act
		sta $fffe
		lda #>irq_act
		sta $ffff
		pla
		tay
		pla
		tax
		pla
		rti
}

__noinline void wait_frame(void)
{
	__asm volatile
	{
		ldx frame_lo
.wl:		cpx frame_lo
		bne .wd
		inc idle_lo
		bne .wl
		inc idle_mid
		bne .wl
		inc idle_hi
		jmp .wl
.wd:
	}
}

// Flip the index between the two groups of eight sprites. A single store does
// it, so an IRQ sees the old group or the entire new one. Keep interrupts on:
// masking them here delays the color splits in the title sky past their line.
__noinline void spr_publish(void)
{
	__asm volatile
	{
		lda pub_pending
		beq .ok
		inc lost_pub
		bne .ok
		inc lost_pub_hi
.ok:		lda front
		eor #8
		sta front
		lda #1
		sta pub_pending
	}
}

static void strip_pixel(char *g, char b, char y)
{
	g[(b / 24) * 64 + y * 3 + ((b % 24) >> 3)] |= 0x80 >> (b & 7);
}

void engine_init(void)
{
	__asm volatile
	{
		sei
		lda #$35
		sta $01
	}

	*(volatile char *)0xdc0d = 0x7f;
	*(volatile char *)0xdd0d = 0x7f;
	{
		volatile char t = *(volatile char *)0xdc0d;
		t = *(volatile char *)0xdd0d;
		(void)t;
	}
	*(volatile char *)0xdc02 = 0xff;
	*(volatile char *)0xdc03 = 0x00;
	*(volatile char *)0xdc00 = 0xff;

	*(volatile char *)0xdd02 |= 3;
	// Select VIC bank 1 and leave the serial bus lines released.
	*(volatile char *)0xdd00 = 2;

	for (char i = 0; i < 16; i++)
	{
		spr_x[i] = 0;
		spr_y[i] = 0;
		spr_ptr[i] = SPR_PTR(0);
		spr_col[i] = 1;
	}
	spr_msb[0] = 0;
	spr_msb[1] = 0;
	front = 0;
	pub_pending = 0;
	*(volatile char *)0x7fff = 0;

	*(volatile char *)0xd011 = 0x2b;
	*(volatile char *)0xd016 = 0x18;
	*(volatile char *)0xd018 = 0x08;
	*(volatile char *)0xd015 = 0xff;
	*(volatile char *)0xd017 = 0x00;
	*(volatile char *)0xd01b = 0x00;
	*(volatile char *)0xd01a = 0x00;
	*(volatile char *)0xd021 = 11;
	*(volatile char *)0xd020 = 0;

	*(void **)0xfffa = ENGINE_NMI;
	irq_top_vec = (void *)irq_top;
	*(void **)0xfffe = irq_top;

	*(volatile char *)0xd012 = 8;
	*(volatile char *)0xd019 = 0xff;
	*(volatile char *)0xd01a = 0x01;

	// CIA2 timer A provides a roughly 60 Hz clock independently of the 50 Hz
	// display.
	*(volatile char *)0xdd04 = 0x21;
	*(volatile char *)0xdd05 = 0x40;
	*(volatile char *)0xdd0e = 0x11;
	*(volatile char *)0xdd0d = 0x81;
	__asm volatile { cli }
}

static char ld_f0;

void level_draw_begin(char maze, char pal)
{
	ld_f0 = frame_lo;
	lamp_block = 1;

	d011_open = 0x23;
	d011_norm = 0x2b;
	wait_frame();
	wait_frame();

	char f1 = frame_lo;
	md_draw(maze, pal);
	lzo_frames = frame_lo - f1;
	fill_frames = 0;
	*(volatile char *)0xd021 = theme_bg[pal];
	lamp_base = theme_border[pal];
	*(volatile char *)0xd020 = theme_border[pal];
}

void level_draw_end(void)
{
	d011_open = 0x33;
	d011_norm = 0x3b;
	wait_frame();
	wait_frame();
	lamp_block = 0;
	level_frames = frame_lo - ld_f0;
}

void level_draw(char maze, char pal)
{
	level_draw_begin(maze, pal);
	level_draw_end();
}

void gold_set(char r, char c, char state)
{
	unsigned off = GOLD_PATCH_OFFSET(gold_row_to_vrow_[r], state);
	const char *p = gold_bin + off;
	for (char l = 0; l < 10; l++)
	{
		volatile char *a = (volatile char *)GOLD_BMP_ADDR(c, r, l);
		a[0] = p[0];
		a[8] = p[1];
		p += 2;
	}
}

volatile char band_on;
void *band_a_vec;
volatile char tb_i;
volatile char tb_n;
volatile char tb_bline;
volatile char tb_a[8];
volatile char tb_b[8];
volatile char tb_col[8];
volatile char tb_dly[8];

void title_bands(char on)
{
	band_a_vec = (void *)irq_band_a;
	band_on = on;
}
