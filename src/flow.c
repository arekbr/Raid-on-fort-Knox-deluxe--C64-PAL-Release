// Title pages, bonuses and high scores. Text is queued in character units so
// longer messages can be rendered over several frames.

#include "flow.h"
#include "engine.h"
#include "logic.h"
#include "render.h"
#include "hud.h"
#include "title.h"
#include "demo.h"

#pragma section(flowbss, 0, , , bss)
#pragma section(flowtxt, 0)
#pragma region(flowbss, 0x5b30, 0x5c00, , , { flowbss })
#pragma region(flowtxt, 0x7f40, 0x7fff, , , { flowtxt })
#pragma code(flowcode)
#pragma data(flowcode)
#pragma bss(flowbss)
#pragma optimize(push)
#pragma optimize(1, size, outline)

extern volatile char d011_open;
extern volatile char d011_norm;
extern char drawn_maze;

#define JOYP (*(volatile char *)0xdc00)
#define BITMAP ((char *)0x6000)

volatile char fl_run;
volatile char fl_page;
char fl_active;
unsigned fl_t;
unsigned fl_dur[PAGE_COUNT] = {500, 500, 300, 300};
char fl_stage;
volatile char fl_job;
char rec_row[5][12];

static char fl_fresh;
static char fl_banner;
static char fl_last;
static char fl_wp;
static char nm[3];

static const unsigned char nib[16] = {0x00, 0x03, 0x0c, 0x0f, 0x30, 0x33, 0x3c, 0x3f,
                                      0xc0, 0xc3, 0xcc, 0xcf, 0xf0, 0xf3, 0xfc, 0xff};

static void put_char(char cx, char ln, char ch, char col)
{
	// Font slots 1-26 are uppercase, 65-90 lowercase.
	char code = ch >= 'a' ? ch - 'a' + 65 : ch >= 'A' ? ch - 'A' + 1 : ch;
	const unsigned char *g = hud_font() + ((unsigned)code << 3);
	char *p = BITMAP + (((unsigned)ln * 5) << 7) + ((unsigned)cx << 3);
	for (char h = 0; h < 2; h++)
	{
		for (char r = 0; r < 4; r++)
		{
			char v = *g++;
			char a = nib[v >> 4];
			char c = nib[v & 15];
			p[0] = a;
			p[1] = a;
			p[8] = c;
			p[9] = c;
			p += 2;
		}
		p += 312;
	}
	volatile char *k = COLOR_RAM + (unsigned)ln * 80 + cx;
	k[0] = col;
	k[1] = col;
	k[40] = col;
	k[41] = col;
}

static const char *q_s[12];
static char q_cx[12], q_ln[12], q_col[12], q_n, q_i, q_c;

static void qadd(char ln, char col, const char *s)
{
	char n = 0;
	while (s[n])
		n++;
	q_s[q_n] = s;
	q_cx[q_n] = 20 - n;
	q_ln[q_n] = ln;
	q_col[q_n] = col;
	q_n++;
}

// Each string starts with a row and color. A zero row ends the list.
static void qscript(const char *p)
{
	while (*p)
	{
		char ln = *p++ - 1;
		char col = *p++ - 1;
		qadd(ln, col, p);
		while (*p++)
			;
	}
}

static char qwork(char budget)
{
	while (q_i < q_n)
	{
		const char *s = q_s[q_i];
		char ch;
		while ((ch = s[q_c]) != 0)
		{
			if (ch != ' ')
			{
				if (!budget)
					return 0;
				budget--;
				put_char(q_cx[q_i] + q_c * 2, q_ln[q_i], ch, q_col[q_i]);
			}
			q_c++;
		}
		q_c = 0;
		q_i++;
	}
	q_n = 0;
	q_i = 0;
	return 1;
}

static void qreset(void)
{
	q_n = 0;
	q_i = 0;
	q_c = 0;
}

static void clear_pages(char from, char n)
{
	char *p = BITMAP + ((unsigned)from << 8);
	drawn_maze = 0xff;
	while (n--)
	{
		char i = 0;
		do
			p[i++] = 0;
		while (i);
		p += 256;
	}
}

// After 31 complete pages only 64 bytes remain in the bitmap. The help text
// begins immediately after them at $7F40.
static void clear_tail(void)
{
	char *p = BITMAP + 0x1f00;
	for (char i = 0; i < 0x40; i++)
		p[i] = 0;
}

static void screen_off(void)
{
	d011_open = 0x23;
	d011_norm = 0x2b;
	wait_frame();
	wait_frame();
}

static void screen_on(void)
{
	d011_open = 0x33;
	d011_norm = 0x3b;
	wait_frame();
	wait_frame();
}

static void page_open(void)
{
	screen_off();
	if (title_on)
		title_leave();
	clear_pages(0, 31);
	clear_tail();
	*(volatile char *)0xd021 = 0;
	*(volatile char *)0xd020 = 0;
}

static void qflush(void)
{
	while (!qwork(255))
		;
}

#pragma data(flowtxt)
static const char instr_txt[] =
	"\001\010HOW TO PLAY\0"
	"\003\002TAKE ONE BAR\0"
	"\004\002UP THE SHAFT\0"
	"\005\013GUARDS SPEED UP\0"
	"\006\013AS YOU CARRY GOLD\0"
	"\007\004TIME LEFT = POINTS\0"
	"\010\016EMPTY ALL VAULTS\0"
	"\011\016FOR THE NEXT MAZE\0"
	"\013\020JOYSTICK PORT 2\0"
	"\014\010F1 OR FIRE TO PLAY\0";

#pragma data(mazedata)
static const char credits_txt[] =
	"\001\010CREDITS\0"
	"\003\004ORIGINAL VIC-20 GAME\0"
	"\004\002BY JOHN MOYNIHAN\0"
	"\005\020(C) COMMODORE 1982\0"
	"\010\016LOADER BY KRILL\0"
	"\011\020Oscar64 + Exomizer\0"
	"\014\010F1 OR FIRE TO PLAY\0";
#pragma data(flowcode)

static void rec_page(char hl)
{
	qadd(0, 7, "HIGH SCORES");
	if (hl == 0xff)
		qadd(9, 7, "F1 OR FIRE TO PLAY");
	for (char r = 0; r < 5; r++)
		qadd(2 + r, r == hl ? 7 : (r == 0 ? 1 : 15), rec_row[r]);
}

static void goto_page(char p)
{
	fl_t = 0;
	if (p == PAGE_TITLE)
	{
		hud_mode(HUD_TITLE);
		title_enter();
		fl_page = PAGE_TITLE;
		return;
	}
	page_open();
	hud_mode(HUD_SPLASH);
	if (p == PAGE_HELP)
		qscript(instr_txt);
	else if (p == PAGE_SCORES)
		rec_page(0xff);
	else
		qscript(credits_txt);
	qflush();
	screen_on();
	fl_page = p;
}

#define KEY_C 20

static void cycle_step(void)
{
	fl_t++;

	if (keycode == KEY_C)
	{
		if (fl_page != PAGE_CREDITS)
			goto_page(PAGE_CREDITS);
		else
			fl_t = 0;
		return;
	}
	if (keycode != 64 || (JOYP & 15) != 15)
	{
		if (fl_page)
			goto_page(PAGE_TITLE);
		else
			fl_t = 0;
		return;
	}
	if (fl_t >= fl_dur[fl_page])
	{
		if (fl_page == PAGE_CREDITS)
		{
			fl_active = 0;
			demo_start();
		}
		else
			goto_page(fl_page + 1);
	}
}

__noinline void flow_title(void)
{
	fl_active = 1;
	fl_page = PAGE_TITLE;
	fl_t = 0;
	fl_last = frame_lo;
	fl_run = 1;
}

__noinline void flow_stop(void)
{
	if (fl_banner)
		border_override = 0xff;
	fl_active = 0;
	fl_page = PAGE_TITLE;
	fl_job = 0;
	fl_banner = 0;
	demo_fire = 0;
	qreset();
}

__noinline void flow_idle(void)
{
	if (frame_lo == fl_last)
		return;
	fl_last = frame_lo;
	if (fl_banner)
	{
		fl_banner--;

		border_override = (fl_banner & 8) ? 6 : 0;
		if (!fl_banner)
			border_override = 0xff;
	}
	if (fl_job == 1)
	{
		if (fl_wp < 30)
		{
			clear_pages(fl_wp, 2);
			fl_wp += 2;
		}
		else
		{
			clear_pages(30, 1);
			clear_tail();
			fl_job = 2;
		}
	}
	else if (fl_job == 2)
	{
		if (qwork(5))
			fl_job = 0;
	}
	else if (fl_active)
	{
		if (demo_fire)
		{
			demo_go = 1;
		}
		else
			cycle_step();
	}
	if (!fl_active && !fl_job && !fl_banner)
		fl_run = 0;
}

static char *cat(char *d, const char *s)
{
	while (*s)
		*d++ = *s++;
	return d;
}

static char *put_num(char *d, char n)
{
	*d++ = '0' + (n > 9 ? 9 : n);
	return d;
}

// Initialize the record table once per load. Its five entries survive a return
// to the title.
static char rec_magic = 0x5a;

__noinline void flow_newgame(void)
{
	if (rec_magic == 0x5a)
	{
		rec_magic = 0;
		for (char i = 0; i < 5; i++)
		{
			cat(rec_row[i], "0 --- 00000");
			rec_row[i][0] = '1' + i;
			rec_row[i][11] = 0;
		}
	}
	fl_fresh = 1;
	fl_active = 0;
	fl_banner = 0;
	fl_run = 0;
	fl_job = 0;
	fl_page = PAGE_TITLE;
	qreset();
}

__noinline void flow_intro(void)
{
	if (fl_fresh)
	{
		fl_fresh = 0;
		fl_stage = nguards;
	}
	fl_banner = 100;
	fl_run = 1;
}

static char bb1[12];
static char bb2[14];

__noinline void flow_bonus(void)
{
	fl_stage++;
	fl_banner = 0;
	fl_active = 0;
	char *d = bb1;
	*d++ = '+';
	*d++ = '0' + nguards;
	d = cat(d, "00 POINTS");
	*d = 0;

	d = cat(bb2, "NEXT MAZE");
	*d = 0;
	qreset();
	qscript("\004\010BONUS MAZE\0\006\002VAULTS EMPTY\0");
	qadd(7, 5, bb1);
	qadd(9, 14, bb2);
	fl_wp = 0;
	fl_job = 1;
	fl_run = 1;
}

#pragma code(mazedata)
#pragma data(mazedata)

static void wait_n(unsigned n)
{
	while (n--)
	{
		wait_frame();
		hud_frame();
	}
}

static void draw_name(char pos, char flash)
{
	for (char i = 0; i < 3; i++)
	{
		char col = i < pos ? 1 : 12;
		if (i == pos)
			col = flash ? 7 : 1;
		put_char(15 + i * 4, 9, nm[i], col);
	}
}

// Index by the CIA matrix code. Spaces here are keys with no letter
// assignment.
static const char name_keys[] =
	"         WA ZSE  RD CFTX YG BHUV IJ MKON PL                   Q ";

// Wait for neutral input after Game Over. Letters advance immediately, while
// joystick directions can repeat after a short delay.
static void entry(void)
{
	char pos = 0, last = 0, hold = 0, armed = 0, previous = 64;
	unsigned left = 1002;
	nm[0] = nm[1] = nm[2] = 'A';
	draw_name(0, 1);
	while (pos < 3 && left)
	{
		wait_n(1);
		left--;
		char j = ~JOYP & 0x1f;
		char key = keycode;
		if (key == 4 || key == 1)
			j |= 16;
		if (key == 0)
			j |= 4;
		if (!armed)
		{
			if (!j && key == 64)
				armed = 1;
			continue;
		}
		char dirs = j & 15, act = 0;
		if (dirs != (last & 15))
		{
			hold = 0;
			act = dirs;
		}
		else if (dirs)
		{
			hold++;
			if (hold >= 15)
			{
				hold = 11;
				act = dirs;
			}
		}
		if (act & 1)
			nm[pos] = nm[pos] == 'Z' ? 'A' : nm[pos] + 1;
		if (act & 2)
			nm[pos] = nm[pos] == 'A' ? 'Z' : nm[pos] - 1;
		if ((act & 4) && pos)
			pos--;
		if (key < 64 && key != previous && name_keys[key] != ' ')
			nm[pos++] = name_keys[key];
		else if ((j & 16) && !(last & 16))
			pos++;
		previous = key;
		last = j;
		draw_name(pos, (left >> 3) & 1);
	}
}

__noinline void flow_over(void)
{
	render_hide();
	fl_active = 0;
	fl_banner = 0;
	fl_job = 0;
	qreset();

	// Compare all five digits left to right. Keep earlier entries above a tied
	// score.
	char rank = 5;
	for (char i = 0; i < 5 && rank == 5; i++)
		for (char j = 0; j < 5; j++)
		{
			char a = sv[j], b = rec_row[i][6 + j];
			if (a != b)
			{
				if (a > b)
					rank = i;
				break;
			}
		}
	char sb[6];
	for (char j = 0; j < 5; j++)
	{
		sb[j] = sv[j];
		if (!rank)
			sv[16 + j] = sv[j];
	}
	sb[5] = 0;
	page_open();
	qscript("\002\013GAME OVER\0\004\020YOUR SCORE\0");
	qadd(4, 1, sb);
	if (rank < 5)
		qscript("\007\010NEW HIGH SCORE\0\010\002TYPE OR USE JOYSTICK\0\014\020F1 OR FIRE = NEXT\0");
	else
		qscript("\010\014TRY AGAIN!\0");
	qflush();
	screen_on();
	if (rank < 5)
	{
		entry();
		for (char i = 4; i > rank; i--)
			for (char j = 2; j < 11; j++)
				rec_row[i][j] = rec_row[i - 1][j];
		for (char j = 0; j < 3; j++)
			rec_row[rank][2 + j] = nm[j];
		for (char j = 0; j < 5; j++)
			rec_row[rank][6 + j] = sv[j];
		wait_n(25);
		page_open();
		rec_page(rank);
		qflush();
		screen_on();
	}
	wait_n(150);
}

#pragma optimize(pop)
#pragma code(code)
#pragma data(data)
#pragma bss(bss)
