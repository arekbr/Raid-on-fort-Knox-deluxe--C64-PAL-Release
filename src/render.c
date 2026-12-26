// Interpolate the simulation at the PAL display rate. Sprite 0 belongs to the
// player. Slots 1 through 7 belong to the guards.

#include "render.h"
#include "engine.h"
#include "gfx/sprite_ids.h"
#include "gfx/themes.h"
#include "gfx/gold.h"
#include "fx.h"

#define NA 8
#define TILE_WALL_R 0x5c
#define HIDDEN_PTR 119

static const unsigned colx[22] = {
	8, 24, 40, 56, 72, 88, 104, 120, 136, 152, 168, 184,
	200, 216, 232, 248, 264, 280, 296, 312, 328, 344};
static const unsigned char rowy[20] = {
	51, 51, 61, 71, 81, 91, 101, 111, 121, 131, 141, 151,
	161, 171, 181, 191, 201, 211, 221, 231};

static const unsigned char ytab[65] = {
	0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1,
	2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3,
	4, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5,
	6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7,
	8, 8, 8, 8, 8, 8, 9, 9, 9, 9, 9, 9, 10};

static const unsigned char div3[72] = {
	0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5, 6, 6, 6, 7, 7, 7,
	8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
	8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8};

static const int dirofs_px[4] = {-22, -1, 1, 22};

volatile char rn_mode;
volatile char rn_dying;
volatile char rn_last;
volatile char rn_late;

static char *hole;
static char *k_cell[NA];
static char k_r[NA];
static char k_c[NA];
static char k_seen[NA];
static char k_stamp[NA];
static char k_per[NA];
static char k_adir[NA];
static char k_gs;

static unsigned k_px;
static char k_py;

static char c_i;
static char *c_cell;
static char c_dir;
static char c_d;
static char c_stamp;
static char c_sj;
static char c_sf;
static unsigned o_x;
static char o_y;
static char o_frame;
static char o_stand;
static char o_off;

static char dk;
static char death_frame;
static char catcher;
static unsigned death_x;
static char death_y;
static unsigned catch_x0;
static char catch_y0;
static char catch_x_first;
static char catch_cd;

static char gold_drawn[9];
static char gold_budget = 1;

// Cache the row and column while an actor stays in the same grid cell.
static void cell_rc(char i, char *cell)
{
	char *old = k_cell[i];
	if (cell == old + 1)
		k_c[i]++;
	else if (cell == old - 1)
		k_c[i]--;
	else if (cell == old + 22)
		k_r[i]++;
	else if (cell == old - 22)
		k_r[i]--;
	else
	{
		unsigned off = (unsigned)(cell - shadow);
		char r = 0;
		while (off >= 22)
		{
			off -= 22;
			r++;
		}
		k_r[i] = r;
		k_c[i] = (char)off;
	}
	k_cell[i] = cell;
}

// Each step has eight phases. The timer fraction gives eight substeps per
// phase. Measure the remaining distance back from the destination cell.
static void actor_calc(void)
{
	char i = c_i;
	char *cell = c_cell;
	char moved = cell != k_cell[i];
	if (moved)
	{
		// The first sample seeds the cache. Later cell changes start a new
		// step even if the eight-bit clock wrapped while the actor was idle.
		moved = k_cell[i] != shadow;
		cell_rc(i, cell);
	}
	char r = k_r[i];
	char c = k_c[i];
	char dir = c_dir;
	char d = c_d;

	char st = c_stamp;
	if (moved || st != k_seen[i])
	{
		k_seen[i] = st;
		k_stamp[i] = st;

		k_per[i] = i ? (gspeed < k_gs ? gspeed : k_gs) : 1;
		k_adir[i] = dir;
	}
	char adir = k_adir[i];
	char per = k_per[i];
	// A sample just before the latest movement must not extrapolate into the
	// next cell.
	char diff = c_sj - k_stamp[i];
	char age;
	if (diff & 0x80)
		age = 0;
	else if (diff >= 8)
	{
		k_stamp[i] = c_sj - 8;
		age = 64 + c_sf;
	}
	else
		age = (diff << 3) + c_sf;
	char sub;
	if (per == 1)
		sub = age;
	else if (per == 2)
		sub = age >> 1;
	else
		sub = div3[age];
	if (sub > 8)
		sub = 8;
	char q = ((d - 1) << 3) + sub;
	char n = 64 - q;

	unsigned x = colx[c];
	char y = rowy[r];
	if (adir == DIR_UP)
	{
		o_off = ytab[n];
		y += o_off;
	}
	else if (adir == DIR_DOWN)
	{
		o_off = ytab[n];
		y -= o_off;
	}
	else if (adir == DIR_LEFT)
	{
		o_off = n >> 2;
		x += o_off;
	}
	else
	{
		o_off = n >> 2;
		x -= o_off;
	}
	o_x = x;
	o_y = y;
	char thr = (per << 3) + 4;
	o_stand = (d == 8 && age >= thr);
	o_frame = (dir << 2) + (o_stand ? 1 : (((d - 1) >> 1) & 3));
}

static void put_hidden(char slot)
{
	spr_x[slot] = 0;
	spr_y[slot] = 0;
	spr_ptr[slot] = HIDDEN_PTR;
	spr_col[slot] = 0;
}

static void render_sync(void)
{
	if (pub_pending)
		wait_frame();
}

void render_hide(void)
{
	render_sync();
	char b = front ^ 8;
	for (char i = 0; i < NA; i++)
		put_hidden(b + i);
	spr_msb[b >> 3] = 0;
	spr_publish();
	rn_mode = 0;
}

static char in_hole(void)
{
	return c_cell == hole || (o_off && c_cell - dirofs_px[k_adir[c_i]] == hole);
}

static char p_frame;
static char p_col;
static char p_slot;

static void put_sprite(void)
{
	char s = p_slot;
	spr_x[s] = (char)o_x;
	spr_y[s] = o_y;
	spr_ptr[s] = SPR_PTR(p_frame);
	spr_col[s] = p_col;
}

void render_frame(void)
{
	char f, sj, sf;
	do
	{
		f = frame_lo;
		sj = sample_jiffy;
		sf = sample_frac;
	} while (f != frame_lo);
	rn_last = f;
	if (!rn_mode)
		return;
	if (pcount > 8 && !rn_dying)
		return;

	c_sj = sj;
	c_sf = sf;
	char n = nguards;
	char b = front ^ 8;
	char msb = 0;
	char mask = 1;

	p_slot = b;
	if (rn_dying)
	{
		o_x = death_x;
		o_y = death_y;
		p_frame = death_frame;
		p_col = fx_death_color(dk);
		put_sprite();
	}
	else
	{
		c_i = 0;
		c_cell = pp;
		c_dir = pdir;
		c_d = 8 - pcount;
		c_stamp = p_jiffy;
		actor_calc();
		k_px = o_x;
		k_py = o_y;
		if (hole && in_hole())
			put_hidden(b);
		else
		{
			p_frame = (carry ? SPR_THIEF_CARRY : SPR_THIEF) + o_frame;
			p_col = carry ? SPR_COL_THIEF_CARRY : SPR_COL_THIEF;
			put_sprite();
		}
	}
	if (o_x & 0x100)
		msb = 1;

	char gcol = gspeed == 1 ? SPR_COL_GUARD_ALARM : SPR_COL_GUARD;
	for (char g = 0; g < n; g++)
	{
		char i = g + 1;
		mask <<= 1;
		p_slot = b + i;
		c_i = i;
		c_cell = gpos[g];
		c_dir = gdir[g];
		c_d = 8 - gphase[g];
		c_stamp = g_jiffy[g];
		actor_calc();
		if (hole && in_hole())
		{
			put_hidden(p_slot);
			continue;
		}
		p_frame = SPR_GUARD + o_frame;
		p_col = gcol;
		if (rn_dying && i == catcher)
		{
			char k = dk > 8 ? 8 : dk;
			char k1 = k > 4 ? 8 : (k << 1);
			char k2 = k > 4 ? ((k - 4) << 1) : 0;
			int dx = (int)death_x - (int)catch_x0;
			int dy = (int)death_y - (int)catch_y0;
			if (!dx || !dy)
			{
				k1 = k;
				k2 = k;
			}
			o_x = catch_x0 + ((dx * (catch_x_first ? k1 : k2)) >> 3);
			o_y = catch_y0 + ((dy * (catch_x_first ? k2 : k1)) >> 3);
			p_frame = SPR_GUARD_CATCH + c_dir;
		}
		put_sprite();
		if (o_x & 0x100)
			msb |= mask;
	}
	for (char i = n + 1; i < NA; i++)
	{
		put_hidden(b + i);
		k_stamp[i] = sj - 8;
	}
	spr_msb[b >> 3] = msb;
	k_gs = gspeed;
	if (rn_dying && dk < 255)
		dk++;
	if (frame_lo != f)
	{
		rn_late++;
		return;
	}
	spr_publish();
}

void render_init(void)
{
	rn_mode = 0;
	rn_dying = 0;
	for (char i = 0; i < NA; i++)
		k_cell[i] = shadow;
	gold_reset();
	render_hide();
}

void render_start(void)
{
	wait_frame();
	char sj = sample_jiffy;
	for (char i = 0; i < NA; i++)
	{
		k_cell[i] = shadow;
		k_r[i] = 0;
		k_c[i] = 0;
		k_stamp[i] = sj - 8;
		k_per[i] = i ? gspeed : 1;
	}
	k_seen[0] = p_jiffy;
	k_adir[0] = pdir;
	for (char g = 0; g < 7; g++)
	{
		k_seen[g + 1] = g_jiffy[g];
		k_adir[g + 1] = gdir[g];
	}
	rn_dying = 0;
	rn_mode = 1;
	k_gs = gspeed;
	hole = (char *)0;
	if (MAZE_WALL(16, 18))
		hole = CELL(16, 18);
	render_frame();
}

static unsigned f_x;
static char f_y;

#pragma code(flowcode)
static char feet_free(void)
{
	unsigned yf = (unsigned)f_y + 15;
	char r = 0;
	if (yf >= 57)
	{
		yf -= 57;
		r = 1;
		while (yf >= 10)
		{
			yf -= 10;
			r++;
		}
	}
	unsigned xl = f_x - 24;
	char cl = 1;
	while (xl >= 16)
	{
		xl -= 16;
		cl++;
	}
	char ch = xl ? cl + 1 : cl;
	if (r > 22 || ch > 21)
		return 0;
	const char *t = shadow + (unsigned)r * 22 + cl;
	return *t != TILE_WALL_R && t[ch - cl] != TILE_WALL_R;
}
#pragma code(code)

void render_death_step(char x)
{
	if (x == 15)
	{
		rn_dying = 1;
		dk = 0;
		death_x = k_px;
		death_y = k_py;
		unsigned best = 0xffff;
		char found = 0;
		catcher = 1;
		c_sj = sample_jiffy;
		c_sf = sample_frac;
		for (char g = 0; g < nguards; g++)
		{
			c_i = g + 1;
			c_cell = gpos[g];
			c_dir = gdir[g];
			c_d = 8 - gphase[g];
			c_stamp = g_jiffy[g];
			actor_calc();
			if (hole && in_hole())
				continue;
			int dx = (int)o_x - (int)death_x;
			int dy = (int)o_y - (int)death_y;
			if (dx < 0)
				dx = -dx;
			if (dy < 0)
				dy = -dy;
			unsigned dist = (unsigned)dx + (unsigned)dy;
			if (dist < best)
			{
				best = dist;
				catcher = g + 1;
				catch_x0 = o_x;
				catch_y0 = o_y;

				catch_cd = o_off ? k_adir[c_i] : c_dir;
				found = 1;
			}
		}

		if (found)
		{
			catch_x_first = catch_cd == DIR_LEFT || catch_cd == DIR_RIGHT;

			f_x = death_x;
			f_y = catch_y0;
			char xok = feet_free();
			f_x = catch_x0;
			f_y = death_y;
			if (xok != feet_free())
				catch_x_first = xok;
		}
	}
	death_frame = SPR_THIEF_DEATH + ((15 - x) >> 1);
}

void gold_reset(void)
{
	fx_reset();
	for (char i = 0; i < 9; i++)
		gold_drawn[i] = 0xff;
}

// Patch only changed vault tiles during play. Level setup can redraw all nine
// in one pass.
static void gold_cells(void)
{
	char i = 0;
	for (char row = 9; row <= 13; row += 2)
	{
		const char *p = CELL(row, 4);
		for (char c = 4; c <= 6; c++)
		{
			char t = *p++;
			char s = t == 0x51 ? GOLD_STATE_FULL : (t == 0x57 ? GOLD_STATE_HALF : GOLD_STATE_EMPTY);
			if (s != gold_drawn[i])
			{
				gold_set(row, c, s);
				gold_drawn[i] = s;
				if (gold_budget)
					return;
			}
			i++;
		}
	}
}

__noinline void gold_sync(void)
{
	gold_cells();
	if (gold_budget)
		fx_glint_step(gold_drawn);
}

void gold_sync_all(void)
{
	gold_budget = 0;
	gold_cells();
	gold_budget = 1;
}
