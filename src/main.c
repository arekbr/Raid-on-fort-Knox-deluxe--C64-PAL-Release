// Raid on Fort Knox Deluxe for the PAL Commodore 64
// Original VIC-20 game developed by John Moynihan. (C) Commodore 1982.
// Loader by Krill.
// Built with Oscar64, ca65, ld65 and Exomizer.

// Oscar64 entry point and the interface between game events, graphics and
// sound. Copy the demo and optional music out of bitmap RAM before enabling
// the display.

#pragma stacksize(192)
#pragma heapsize(0)
#pragma region(main, 0x0880, 0x4000, , , { code, data, bss, heap, stack })

#include "engine.h"
#include "render.h"
#include "hud.h"
#include "sound.h"
#include "title.h"
#include "flow.h"
#include "demo.h"

char drawn_maze = 0xff;
static char drawn_pal = 0xff;

#define MAZE_OF(p) ((p) & 3)

__noinline void ui_splash(void)
{
	demo_restore();
	flow_newgame();
}

static char snd_title;
static char snd_intro;
static char snd_pal = 0xff;
static char m_down;

#define KEY_M 36

// 64 is the idle keyboard matrix index. Remember the last key so that holding
// Space selects just one level.
volatile char gk_last = 64;

__noinline void ui_title(void)
{
	gk_last = 64;
	render_hide();
	hud_mode(HUD_TITLE);
	title_enter();
	snd_pal = 0xff;
	snd_intro = 0;
	if (!(snd_title && music_playing()))
	{
		sfx_req = 0;
		music_play(MUS_TITLE);
		snd_title = 1;
	}
	flow_title();
}

__noinline void ui_level_start(void)
{
#ifdef WITH_PSID
	psid_stop();
#endif
	flow_stop();
	if (title_on)
	{
		title_leave();
		drawn_maze = 0xff;
		drawn_pal = 0xff;
	}
	char maze = MAZE_OF(pal);
	// A lost life can reuse the maze. Restore only the vaults in that case.
	if (maze != drawn_maze || pal != drawn_pal)
	{
		render_hide();
		level_draw_begin(maze, pal & 3);
		gold_reset();
		gold_sync_all();
		level_draw_end();
		drawn_maze = maze;
		drawn_pal = pal;
	}
	else
		gold_sync_all();
	hud_mode(HUD_GAME);
	render_start();
	snd_title = 0;
	sfx_req = 0;
	if (pal != snd_pal)
	{
		snd_pal = pal;
		snd_intro = 1;
		music_play(MUS_INTRO);
		flow_intro();
	}
	else
	{
		snd_intro = 0;
		sound_game(1);
	}
	if (demo_on)
		demo_level();
}

// Pause the demo during the bonus screen so it cannot queue moves for the next
// maze.
__noinline void ui_bonus(void)
{
	if (demo_on)
		demo_pause();
	render_hide();
	hud_mode(HUD_BONUS);
	snd_intro = 0;
	sfx_req = 0;
	music_play(MUS_BONUS);
	flow_bonus();
}

__noinline void ui_death_step(char x)
{
	if (demo_on)
		demo_death(x);
	render_death_step(x);
}

__noinline void ui_over(void)
{
	if (demo_on)
		return;
	hud_mode(HUD_OVER);
	snd_intro = 0;
	sfx_req = 0;
	music_play(MUS_OVER);
	flow_over();
}

static char hud_due;

static char raster_safe(void)
{
	char r = *(volatile char *)0xd012;
	return !(*(volatile char *)0xd011 & 0x80) && r >= 50 && r < 170;
}

__noinline void ui_idle(void)
{
	if (keycode == KEY_M)
	{
		if (!m_down)
		{
			m_down = 1;
			sound_bass_toggle();
		}
	}
	else
		m_down = 0;

	if (snd_intro && (sfx_req || !music_playing()))
	{
		snd_intro = 0;
		sound_game(1);
	}
	if (frame_lo != rn_last)
	{
		if (hud_due && raster_safe())
		{
			hud_frame();
			hud_due = 0;
		}
		render_frame();
		if (rn_last & 1)
		{
			hud_due = 1;
			if (rn_mode)
				gold_sync();
		}
	}
	if (title_on)
		title_frame();
	if (demo_on)
		demo_frame();
	if (fl_run)
		flow_idle();
}

static char count_n;

__noinline void ui_count_step(void)
{
	count_n++;
	if (!(count_n & 7))
	{
		wait_frame();
		hud_frame();
	}
}

void ui_getin(void)
{
	__asm volatile
	{
		ldx #0

		lda demo_go
		beq .ng
		lda #0
		sta demo_go
		ldx #$85
		bne .done
.ng:	lda keycode
		cmp gk_last
		beq .done
		sta gk_last
		cmp #4
		bne .n1
		ldx #$85
		bne .done
.n1:	cmp #60
		bne .done
		ldx #$20
.done:	txa
	}
}

int main(void)
{
	demo_install();
#ifdef WITH_PSID
	psid_install();
#endif
	sound_init();
	engine_init();
	demo_init();
	hud_init();
	render_init();
	logic_main();
	return 0;
}
