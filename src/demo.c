// The attract sequence uses the game loop and feeds it active-low joystick
// values. Player input can take over from any title page.

#include "demo.h"
#include "engine.h"
#include "logic.h"

volatile char demo_go;

// Link the routines under KERNAL in pass one. Pass two leaves that address
// range uninitialized and embeds the bytes at $6000 for startup.
void DemoStart, DemoEnd;

#ifdef DEMO_PASS1
#pragma section(democode, 0, DemoStart, DemoEnd)
#else
#pragma section(democode, 0, DemoStart, DemoEnd, bss)
#pragma section(democopy, 0)
#pragma region(democopy, DEMO_STORE, 0x6800, , , { democopy })
#endif
#pragma section(demobss, 0, , , bss)
#pragma region(democode, 0xe000, 0xe500, , , { democode })
#pragma region(demobss, 0xf000, 0xfff0, , , { demobss })

#ifndef DEMO_PASS1
#pragma data(democopy)
__export const char demo_blob[] = {
#embed "demo_blob.bin"
};
#pragma data(data)
#endif

void demo_install(void)
{
	char *d = (char *)0xe000;
	const char *s = (const char *)DEMO_STORE;
	unsigned n = (unsigned)&DemoEnd - (unsigned)&DemoStart;
	while (n--)
		*d++ = *s++;
}

#pragma code(democode)
#pragma data(democode)
#pragma bss(demobss)
#pragma optimize(push)
#pragma optimize(1, size, outline)

#define TILE_SPACE 0x20
#define TILE_WALL 0x5c
#define NCELL 506
#define UNREACH 255
#define SHAFT_CELL 41
#define VAULT_CELL 201
#define DEMO_NEAR_PENALTY 40

volatile unsigned demo_max = 3000;
unsigned demo_t;

static char f0[NCELL], f1[NCELL], f2[NCELL], f3[NCELL];
static char *const fp[4] = {f0, f1, f2, f3};
static unsigned bq[NCELL];
static char built = 0xff;
static char ingame;
static char waiting;

static char saved[5];
static char saved_ok;
static char last_frame;

static const signed char nbofs[4] = {-22, -1, 1, 22};
static const char jbit[4] = {1, 4, 8, 2};

static void bfs(char *f, unsigned goal)
{
	for (unsigned i = 0; i < NCELL; i++)
		f[i] = UNREACH;
	f[goal] = 0;
	unsigned qh = 0, qt = 0;
	bq[qt++] = goal;
	while (qh != qt)
	{
		unsigned c = bq[qh++];
		char d = f[c] + 1;
		for (char k = 0; k < 4; k++)
		{
			unsigned n = c + (int)nbofs[k];
			if (n < NCELL && f[n] == UNREACH && shadow[n] != TILE_WALL)
			{
				f[n] = d;
				bq[qt++] = n;
			}
		}
	}
}

// The absolute grid offset encodes Manhattan distances up to two, including
// diagonals one row away.
static char near_guard(unsigned n)
{
	for (char g = 0; g != nguards; g++)
	{
		int d = (int)(gpos[g] - shadow) - (int)n;
		if (d < 0)
			d = -d;
		if (d <= 2 || (d >= 21 && d <= 23) || d == 44)
			return 1;
	}
	return 0;
}

static void bot(void)
{
	unsigned here = (unsigned)(pp - shadow);
	unsigned goal;
	char *f;
	char gdir;
	if (carry)
	{
		f = f3;
		goal = SHAFT_CELL;
		gdir = 0;
	}
	else
	{
		char best = 255, bd = 0;
		for (char i = 0; i < 3; i++)
			if (vault[i] && (best == 255 || fp[i][here] < bd))
			{
				best = i;
				bd = fp[i][here];
			}
		if (best == 255)
		{
			demo_joy = 0xff;
			return;
		}
		f = fp[best];
		goal = VAULT_CELL + 44u * best;
		gdir = 2;
	}

	if (here == goal || (gdir == 2 && here > goal && here <= goal + 3))
	{
		demo_joy = 0xff ^ jbit[gdir];
		return;
	}
	char pick = 255;
	unsigned cost = 0xffff;
	for (char d = 0; d < 4; d++)
	{
		unsigned n = here + (int)nbofs[d];
		if (n >= NCELL || shadow[n] != TILE_SPACE || f[n] == UNREACH)
			continue;
		unsigned k = f[n];
		if (near_guard(n))
			k += DEMO_NEAR_PENALTY;
		if (k < cost)
		{
			cost = k;
			pick = d;
		}
	}
	demo_joy = pick == 255 ? 0xff : 0xff ^ jbit[pick];
}

void demo_init(void)
{
	saved_ok = 0;
	ingame = 0;
	waiting = 0;
	demo_t = 0;
	last_frame = 0;
	built = 0xff;
}

void demo_start(void)
{
	for (char i = 0; i < 5; i++)
		saved[i] = sv[8 + i];
	saved_ok = 1;
	demo_t = 0;
	ingame = 0;
	waiting = 1;
	demo_abort = 0;
	demo_fire = 0;
	demo_joy = 0xff;
	demo_on = 1;
	demo_go = 1;
}

void demo_restore(void)
{
	waiting = 0;
	demo_go = 0;
	if (saved_ok)
	{
		saved_ok = 0;
		for (char i = 0; i < 5; i++)
			sv[i] = saved[i];
	}
}

// Build one distance field per vault and one for the shaft. Guard positions
// change every step and are evaluated separately.
void demo_level(void)
{
	char maze = pal & 3;
	if (maze != built)
	{
		bfs(f0, VAULT_CELL);
		bfs(f1, VAULT_CELL + 44);
		bfs(f2, VAULT_CELL + 88);
		bfs(f3, SHAFT_CELL);
		built = maze;
	}
	ingame = 1;
	waiting = 0;
}

void demo_pause(void)
{
	ingame = 0;
	demo_joy = 0xff;
}

void demo_death(char x)
{
	ingame = 0;
	demo_joy = 0xff;
	if (x == 0)
		demo_abort = 1;
}

// Several logic passes can occur in one frame. Advance the demo timer only
// once.
void demo_frame(void)
{
	if (frame_lo == last_frame)
		return;
	last_frame = frame_lo;
	demo_t++;
	if (waiting && !demo_abort)
		demo_go = 1;
	if (demo_t >= demo_max)
	{
		demo_abort = 1;
		return;
	}
	if (ingame && !demo_abort)
	{
		bot();
	}
}

#pragma optimize(pop)
#pragma code(code)
#pragma data(data)
#pragma bss(bss)
