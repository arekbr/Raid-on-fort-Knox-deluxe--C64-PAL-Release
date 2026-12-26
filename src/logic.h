// Shared state for the 60 Hz simulation. The foreground owns actor positions,
// score and vault inventory.

#ifndef RFK_LOGIC_H
#define RFK_LOGIC_H

#define SFX_NONE 0
#define SFX_STEP 1
#define SFX_PICKUP 2
#define SFX_DEPOSIT 3
#define SFX_DEATH 4
#define SFX_BONUS 5
#define SFX_OVER 6

extern char shadow[506];
#define CELL(r, c) (shadow + (unsigned)((r) * 22 + (c)))

extern volatile char vsnd[5];
extern volatile char sfx_req;

extern volatile char jiffy;
extern volatile char keycode;
extern volatile char tm[4];

extern volatile char tick_mask;
extern volatile char tick_late;

// Only CIA2 timer A advances the clock. Ignore RESTORE and remember a deferred
// tick while the delivery counter is running.
__asm nmi_tick
{
		pha
		txa
		pha
		lda $dd0d
		and #1
		beq out
		lda tick_mask
		beq go
		lda #1
		sta tick_late
		bne out
go:		inc jiffy
		ldx #3
l1:		lda tm, x
		beq l2
		dec tm, x
l2:		dex
		bpl l1
out:	pla
		tax
		pla
		rti
}

extern char *pp;
extern volatile char pcolor;
extern char *gpos[8];
extern char gdir[8];
extern char gphase[8];
extern char carry, pcount, pdir;
extern signed char lives;
extern char pal, vidx;

#define MAZE_PACKED 45
extern char maze_slot[MAZE_PACKED];
#define MAZE_WALL(r, c) ((maze_slot[(((r) - 2) * 20 + (c) - 1) >> 3] >> ((((r) - 2) * 20 + (c) - 1) & 7)) & 1)
extern char vault[3];
extern char sirenpos, extra_latch;
extern char bar, level, gspeed, barperiod, digit, nguards;
extern char sv[21];

extern char p_jiffy;
extern char g_jiffy[8];

extern volatile char demo_on, demo_abort, demo_joy, demo_fire;

void game_pass(void);

void logic_main(void);

void ui_splash(void);
void ui_title(void);
void ui_level_start(void);
void ui_bonus(void);
void ui_death_step(char x);
void ui_over(void);
void ui_idle(void);
void ui_count_step(void);

void ui_getin(void);

#pragma compile("logic.c")

#endif
