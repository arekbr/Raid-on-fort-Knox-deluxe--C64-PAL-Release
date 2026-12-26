// Animate a glint on the vault tiles and select the palette for the death
// animation. Restore the underlying bitmap before moving a glint.

#include "fx.h"
#include "gfx/gold.h"
#include "gfx/themes.h"

#pragma code(mazedata)
#pragma data(mazedata)

extern const char gold_bin[180];

#define GL_SLOT 24
#define GL_STEP 3
#define GL_FIRST 6

static char gl_ph;
static char gl_v;
static char gl_on;
static volatile char *gl_addr;
static char gl_cell;
static char gl_line;
static char gl_hb;
static char gl_vrow;

void fx_reset(void)
{
	gl_on = 0;
	gl_ph = 0;
	gl_v = 0;
}

static char base_byte(char vrow, char state, char l, char hb)
{
	return gold_bin[GOLD_PATCH_OFFSET(vrow, state) + l * 2 + hb];
}

static void glint_off(const char *drawn)
{
	if (!gl_on)
		return;
	char st = drawn[gl_cell];
	if (st > 2)
		st = GOLD_STATE_EMPTY;
	*gl_addr = base_byte(gl_vrow, st, gl_line, gl_hb);
	gl_on = 0;
}

void fx_glint_step(const char *drawn)
{
	char ph = gl_ph;
	char want = 0xff;
	if (ph >= GL_FIRST && ph < GL_FIRST + GL_STEP * GLINT_N)
	{
		char p = 0;
		char t = ph - GL_FIRST;
		while (t >= GL_STEP)
		{
			t -= GL_STEP;
			p++;
		}
		want = p;
	}

	char v = gl_v;
	char col = v;
	char vrow = 0;
	if (v >= 3)
	{
		col = v - 3;
		vrow = 2;
	}
	char cell = vrow * 3 + col;
	if (want == 0xff)
		glint_off(drawn);
	else
	{
		char st = drawn[cell];
		if (st == GOLD_STATE_FULL || st == GOLD_STATE_HALF)
		{
			char l = glint_line[want];
			char hb = glint_hb[want];
			char b = base_byte(vrow, st, l, hb);
			if ((char)(b & (char)~glint_mask[want]))
			{
				glint_off(drawn);
				char r = vrow ? 13 : 9;
				gl_addr = (volatile char *)GOLD_BMP_ADDR(4 + col, r, l) + (hb ? 8 : 0);
				gl_cell = cell;
				gl_line = l;
				gl_hb = hb;
				gl_vrow = vrow;
				*gl_addr = (b & glint_mask[want]) | glint_bits[vrow >> 1][want];
				gl_on = 1;
			}
			else
				glint_off(drawn);
		}
		else
			glint_off(drawn);
	}
	ph++;
	if (ph == GL_SLOT)
	{
		ph = 0;
		glint_off(drawn);
		v++;
		if (v == 6)
			v = 0;
		gl_v = v;
	}
	gl_ph = ph;
}

char fx_death_color(char dk)
{
	if (dk < 8 || dk >= 32)
		return SPR_COL_THIEF;
	return (dk & 2) ? 2 : SPR_COL_THIEF;
}

#pragma code(code)
#pragma data(data)
