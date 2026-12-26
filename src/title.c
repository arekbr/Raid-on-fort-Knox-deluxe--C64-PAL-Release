// The title combines a multicolor bitmap, raster color bands, moving sprites
// and a scrolling control guide.

#include "title.h"
#include "engine.h"
#include <oscar.h>
#include "gfx/sprite_ids.h"
#include "gfx/themes.h"
#include "hud.h"

#pragma code(mazedata)
#pragma data(mazedata)
#include "gfx/title.h"

#pragma section(flaredata, 0)
#pragma region(flaredata, 0x5300, 0x5400, , , { flaredata })
#pragma data(flaredata)
__export const char flares_bin[256] = {
#embed "gfx/flares.bin"
};
#pragma data(mazedata)

__export const char title_bmp_lzo[] = {
#embed lzo "gfx/title-bitmap.bin"
};
__export const char title_scr_lzo[] = {
#embed lzo "gfx/title-screen.bin"
};
__export const char title_col_lzo[] = {
#embed lzo "gfx/title-color.bin"
};

static const char scroll_txt[] =
	" FIRE OR F1 TO PLAY    SPACE FOR LEVEL    C FOR CREDITS    ";

#define HIDDEN_PTR 119
#define FLARE_PTR 76

#define SLOT_GUARD_L 0
#define SLOT_GUARD_R 1
#define SLOT_THIEF 2
#define SLOT_FLARE 3

volatile char title_on;

extern volatile char d011_open;
extern volatile char d011_norm;
extern char level;

static const unsigned char band_dly[TITLE_BG_COUNT] = {0, 34, 34, 30, 30};

static const unsigned int charoff[20] = {
	0, 1, 2, 64, 65, 66, 128, 129, 130, 192, 193, 194, 256, 257, 258, 320, 321, 322, 384, 385};
static const unsigned char bitmask[8] = {0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01};

static char lv_drawn;
static char sc_i;
static char sc_b;
static char sc_hold;
char sc_new[8];

static void bot_char(char k, char code)
{
	char *p = strip_bot + charoff[k];
	unsigned o = code;
	o <<= 3;
	const unsigned char *g = hud_font() + o;
	for (char r = 0; r < 8; r++)
	{
		*p = g[r];
		p += 3;
	}
}

static char tcode(char ch)
{
	return (ch >= 'A' && ch <= 'Z') ? ch - 64 : ch;
}

static void level_text(void)
{
	static const char lab[] = "LEVEL";
	for (char k = 0; k < 5; k++)
		bot_char(k, tcode(lab[k]));
	bot_char(5, 0x20);
	bot_char(7, 0x20);
	bot_char(6, digit);
	lv_drawn = level;
}

static void scroll_step(void)
{
	if (sc_hold)
	{
		sc_hold--;
		return;
	}
	unsigned o = tcode(scroll_txt[sc_i]);
	o <<= 3;
	const unsigned char *g = hud_font() + o;
	char m = bitmask[sc_b];
	for (char r = 0; r < 8; r++)
		sc_new[r] = (g[r] & m) ? 1 : 0;
	__asm volatile
	{
		ldx #0
		ldy #0
.row:	lda sc_new, y
		lsr
		rol strip_bot + 385, x
		rol strip_bot + 384, x
		rol strip_bot + 322, x
		rol strip_bot + 321, x
		rol strip_bot + 320, x
		rol strip_bot + 258, x
		rol strip_bot + 257, x
		rol strip_bot + 256, x
		rol strip_bot + 194, x
		rol strip_bot + 193, x
		rol strip_bot + 192, x
		rol strip_bot + 130, x
		inx
		inx
		inx
		iny
		cpy #8
		bne .row
	}
	sc_b++;
	if (sc_b == 8)
	{
		sc_b = 0;
		sc_i++;
		if (!scroll_txt[sc_i])
			sc_i = 0;
	}
}

static unsigned ti_gx[2];
static char ti_gdir[2];
static unsigned ti_tx;
static char ti_tdir;
static char fl_c[3];
static char tf_t;
static char tf_last;
static char sc_last;
static char d021_saved;
static char d020_saved;

static const char flare_seq[24] = {0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3, 3, 3, 3, 2, 2, 2, 1, 1, 1, 0, 0, 0};
static const char slot_bit[8] = {1, 2, 4, 8, 16, 32, 64, 128};
static const char flare_col[3] = {1, 1, 1};

static void put(char b, char slot, unsigned x, char y, char ptr, char col, char *msb)
{
	unsigned x9 = x + 24;
	spr_x[b + slot] = (char)x9;
	spr_y[b + slot] = y;
	spr_ptr[b + slot] = ptr;
	spr_col[b + slot] = col;
	if (x9 & 0x100)
		*msb |= slot_bit[slot];
}

static void put_off(char b, char slot)
{
	spr_x[b + slot] = 0;
	spr_y[b + slot] = 0;
	spr_ptr[b + slot] = HIDDEN_PTR;
	spr_col[b + slot] = 0;
}

static void sprites_step(void)
{
	char b = front ^ 8;
	char msb = 0;
	char anim = (tf_t >> 3) & 3;
	tf_t++;
	for (char i = 0; i < 2; i++)
	{
		if (tf_t & 1)
		{
			if (ti_gdir[i] && ti_gx[i] >= title_spot_x2[TITLE_SPOT_GUARD_L + i])
				ti_gdir[i] = 0;
			else if (!ti_gdir[i] && ti_gx[i] <= title_spot_x[TITLE_SPOT_GUARD_L + i])
				ti_gdir[i] = 1;
			if (ti_gdir[i])
				ti_gx[i]++;
			else
				ti_gx[i]--;
		}
		put(b, SLOT_GUARD_L + i, ti_gx[i], 50 + title_spot_y[TITLE_SPOT_GUARD_L + i],
			SPR_PTR(SPR_GUARD + (ti_gdir[i] ? DIR_RIGHT : DIR_LEFT) * 4 + anim), SPR_COL_GUARD, &msb);
	}
	if (ti_tdir && ti_tx >= title_spot_x2[TITLE_SPOT_THIEF])
		ti_tdir = 0;
	else if (!ti_tdir && ti_tx <= title_spot_x[TITLE_SPOT_THIEF])
		ti_tdir = 1;
	if (ti_tdir)
		ti_tx++;
	else
		ti_tx--;
	put(b, SLOT_THIEF, ti_tx, 50 + title_spot_y[TITLE_SPOT_THIEF],
		SPR_PTR(SPR_THIEF_CARRY + (ti_tdir ? DIR_RIGHT : DIR_LEFT) * 4 + anim), SPR_COL_THIEF_CARRY, &msb);
	for (char i = 0; i < 3; i++)
	{
		char c = fl_c[i];
		if (++fl_c[i] >= 96)
			fl_c[i] = 0;
		if (c < 24)
			put(b, SLOT_FLARE + i, title_spot_x[TITLE_SPOT_FLARE_F + i], 50 + title_spot_y[TITLE_SPOT_FLARE_F + i],
				FLARE_PTR + flare_seq[c], flare_col[i], &msb);
		else
			put_off(b, SLOT_FLARE + i);
	}
	put_off(b, 6);
	put_off(b, 7);
	spr_msb[b >> 3] = msb;
	spr_publish();
}

void title_enter(void)
{
	title_on = 0;
	d021_saved = *(volatile char *)0xd021;
	d020_saved = *(volatile char *)0xd020;

	d011_open = 0x23;
	d011_norm = 0x2b;
	wait_frame();
	wait_frame();
	hud_frame();
	oscar_expand_lzo((char *)0x6000, title_bmp_lzo);
	oscar_expand_lzo((char *)0x4000, title_col_lzo);
	for (unsigned i = 0; i < 1000; i++)
		COLOR_RAM[i] = SCREEN_RAM[i];
	oscar_expand_lzo((char *)0x4000, title_scr_lzo);
	*(volatile char *)0xd021 = title_bg_lines[0][1];
	*(volatile char *)0xd020 = TITLE_BORDER;

	for (unsigned i = 0; i < 512; i++)
		strip_bot[i] = 0;
	static const char col[8] = {7, 7, 7, 1, 3, 3, 14, 14};
	for (char i = 0; i < 8; i++)
		strip_col_bot[i] = col[i];
	level_text();

	for (char i = 0; i < 12; i++)
		bot_char(i + 8, tcode(scroll_txt[i]));
	sc_hold = 50;
	sc_i = 12;
	sc_b = 0;

	for (char i = 0; i < 2; i++)
	{
		ti_gx[i] = title_spot_x[TITLE_SPOT_GUARD_L + i] + 8 * i;
		ti_gdir[i] = 1;
	}
	ti_tx = title_spot_x[TITLE_SPOT_THIEF];
	ti_tdir = 1;
	fl_c[0] = 0;
	fl_c[1] = 32;
	fl_c[2] = 64;
	tf_t = 0;
	tf_last = frame_lo;
	sc_last = frame_lo;
	sprites_step();

	char n = 0;
	for (char i = 1; i < TITLE_BG_COUNT; i++)
	{
		char L = 51 + title_bg_lines[i][0];
		tb_a[n] = L - 4;
		tb_b[n] = L - 3;
		tb_col[n] = title_bg_lines[i][1];
		tb_dly[n] = band_dly[i];
		n++;
	}
	tb_n = n;
	title_bands(1);

	d011_open = 0x33;
	d011_norm = 0x3b;
	wait_frame();
	wait_frame();
	title_on = 1;
}

void title_frame(void)
{
	if (!title_on)
		return;
	if (frame_lo != tf_last)
	{
		tf_last = frame_lo;
		sprites_step();
	}
	if (level != lv_drawn || frame_lo != sc_last)
	{
		char r = *(volatile char *)0xd012;
		if (!(*(volatile char *)0xd011 & 0x80) && r >= 50 && r < 120)
		{
			if (level != lv_drawn)
				level_text();
			if (frame_lo != sc_last)
			{
				sc_last = frame_lo;
				scroll_step();
			}
		}
	}
}

void title_leave(void)
{
	title_on = 0;
	title_bands(0);
	wait_frame();
	wait_frame();
	*(volatile char *)0xd021 = d021_saved;
	*(volatile char *)0xd020 = d020_saved;
	char b = front ^ 8;
	for (char i = 0; i < 8; i++)
		put_off(b, i);
	spr_msb[b >> 3] = 0;
	spr_publish();
	for (unsigned i = 0; i < 512; i++)
		strip_bot[i] = 0;
	hud_init();
}

#pragma code(code)
#pragma data(data)
