// Draw the score, records, lives and timer into the two strips of high-
// resolution sprites in the borders.

#include "hud.h"
#include "engine.h"
#include "logic.h"
#include "gfx/font8.h"

#pragma code(mazedata)
#pragma data(mazedata)

static const unsigned charoff[20] = {
	0, 1, 2, 64, 65, 66, 128, 129, 130, 192, 193, 194, 256, 257, 258, 320, 321, 322, 384, 385};

static const unsigned char leadmask[8] = {0x00, 0x80, 0xc0, 0xe0, 0xf0, 0xf8, 0xfc, 0xfe};

static const unsigned char col_top[8] = {15, 15, 1, 1, 15, 1, 1, 1};
static const unsigned char col_bot[8] = {10, 10, 7, 7, 13, 13, 13, 13};

static char top_cache[20];
static char bot_cache[20];
static char bot_want[20];
static char bar_drawn;
static char hud_m;

static unsigned char gcode(char code)
{
	if (code >= 64)
		return code == 0x80 ? FONT_LIFE : 0x20;
	return code;
}

static void draw_top(char k, char code)
{
	char *p = strip_top + charoff[k] + 3;
	unsigned o = gcode(code);
	o <<= 3;
	const unsigned char *g = font8 + o;
	for (char r = 0; r < 7; r++)
	{
		char v = g[r];
		p[0] = v;
		p[3] = v;
		p += 6;
	}
	top_cache[k] = code;
}

static void draw_bot(char k, char code)
{
	char *p = strip_bot + charoff[k];
	unsigned o = gcode(code);
	o <<= 3;
	const unsigned char *g = font8 + o;
	for (char r = 0; r < 8; r++)
	{
		p[0] = g[r];
		p += 3;
	}
	bot_cache[k] = code;
}

static char sc(char ch)
{
	return (ch >= 'A' && ch <= 'Z') ? ch - 64 : ch;
}

static void bot_text(const char *s)
{
	char k = 0;
	while (*s && k < 20)
		bot_want[k++] = sc(*s++);
	while (k < 20)
		bot_want[k++] = 0x20;
}

void hud_init(void)
{
	for (unsigned i = 0; i < 512; i++)
	{
		strip_top[i] = 0;
		strip_bot[i] = 0;
	}
	for (char i = 0; i < 8; i++)
	{
		strip_col_top[i] = col_top[i];
		strip_col_bot[i] = col_bot[i];
	}

	for (char k = 0; k < 20; k++)
		strip_bot[charoff[k] + 42] = 0xaa;
	for (char k = 0; k < 20; k++)
	{
		top_cache[k] = 0xff;
		bot_cache[k] = 0xff;
		bot_want[k] = 0x20;
	}

	static const char lab[] = "SCORE";
	for (char k = 0; k < 5; k++)
		draw_top(k, sc(lab[k]));
	draw_top(5, 0x20);
	draw_top(11, 0x20);
	draw_top(12, sc('H'));
	draw_top(13, sc('I'));
	draw_top(14, 0x20);
	bar_drawn = 0;
	hud_m = HUD_SPLASH;
}

const unsigned char *hud_font(void)
{
	return font8;
}

void hud_mode(char mode)
{
	hud_m = mode;
	if (mode == HUD_SPLASH)
		bot_text("RAID ON FORT KNOX");
	else if (mode == HUD_BONUS)
		bot_text("BONUS MAZE");
	else if (mode == HUD_OVER)
		bot_text("GAME OVER");
	else if (mode == HUD_GAME)
		bot_text("LEVEL       GUARDS");
}

// Only the section between the old and new timer values needs repainting.
static void bar_set(char n)
{
	if (n > 159)
		n = 159;
	char old = bar_drawn;
	if (n == old)
		return;

	if (n > old && n - old > 48)
		n = old + 48;
	else if (old > n && old - n > 48)
		n = old - 48;
	char lo = old < n ? old : n;
	char hi = old < n ? n : old;
	char full = n >> 3;
	char last = hi >> 3;
	for (char b = lo >> 3; b <= last; b++)
	{
		char v;
		if (b < full)
			v = 0xff;
		else if (b == full)
			v = leadmask[n & 7];
		else
			v = 0;
		char *p = strip_bot + charoff[b] + 27;
		p[0] = v;
		p[3] = v;
		p[6] = v;
		p[9] = v;
		p[12] = v;
	}
	bar_drawn = n;
}

void hud_frame(void)
{
	for (char j = 0; j < 5; j++)
	{
		char v = sv[j];
		if (v != top_cache[6 + j])
			draw_top(6 + j, v);
		v = sv[16 + j];
		if (v != top_cache[15 + j])
			draw_top(15 + j, v);
	}

	if (hud_m == HUD_TITLE)
		return;
	if (hud_m == HUD_GAME)
	{
		bot_want[6] = 0x30 + level;
		char n = (lives & 0x80) ? 0 : lives + 1;
		for (char k = 0; k < 3; k++)
			bot_want[9 + k] = (n > k) ? 0x80 : 0x20;
		bot_want[8] = (n > 3) ? 0x80 : 0x20;
		bot_want[19] = 0x30 + nguards;
	}

	char budget = 6;
	for (char k = 0; k < 20 && budget; k++)
	{
		if (bot_want[k] != bot_cache[k])
		{
			draw_bot(k, bot_want[k]);
			budget--;
		}
	}
	bar_set(bar);
}

#pragma code(code)
#pragma data(data)
