// The VIC-II uses bank 1. Its screen starts at $4000, the sprite pointers at
// $43F8 and the multicolor bitmap at $6000.

#ifndef RFK_ENGINE_H
#define RFK_ENGINE_H

#pragma section(sprdata, 0)
#pragma section(stripbss, 0, , , bss)
#pragma section(mazedata, 0)
#pragma region(sprdata, 0x4400, 0x5300, , , { sprdata })
#pragma region(stripbss, 0x5c00, 0x6000, , , { stripbss })

#pragma section(mdblob, 0)
#pragma region(mdblob, 0x8000, 0x8100, , , { mdblob })
#pragma region(mazedata, 0x8100, 0xd000, , , { mazedata })

// Maze drawing can reuse the default text screen after the loader has
// finished.
#pragma section(mdbss, 0, , , bss)
#pragma region(mdbss, 0x0400, 0x0800, , , { mdbss })

// Keep this region above the sound state, including the optional PSID
// trampoline.
#pragma section(flowcode, 0)
#pragma region(flowcode, 0x5470, 0x5b30, , , { flowcode })

#define SCREEN_RAM ((volatile char *)0x4000)
#define COLOR_RAM ((volatile char *)0xd800)
#define SPR_PTRS ((volatile char *)0x43f8)
#define BITMAP_RAM ((volatile char *)0x6000)
#define SPR_FRAMES_ADDR 0x4400u
#define SPR_BASE_BLOCK 16
#define SPR_PTR(frame) ((char)(SPR_BASE_BLOCK + (frame)))
#define STRIP_TOP_ADDR 0x5c00u
#define STRIP_BOT_ADDR 0x5e00u
#define STRIP_TOP_BLOCK 112
#define STRIP_BOT_BLOCK 120

#define STRIP_ROWS 15
#define STRIP_BITS 160
#define STRIP_TOP_YREG 27
#define STRIP_BOT_YREG 254
#define STRIP_BIT_ADDR(base, b, y) ((base) + ((b) / 24) * 64 + (y) * 3 + (((b) % 24) >> 3))

extern volatile char spr_x[16];
extern volatile char spr_y[16];
extern volatile char spr_ptr[16];
extern volatile char spr_col[16];
extern volatile char spr_msb[2];
extern volatile char front;
extern volatile char disp_front;

extern volatile char strip_col_top[8];
extern volatile char strip_col_bot[8];
extern char strip_top[512];
extern char strip_bot[512];

extern volatile char jiffy;
extern volatile char keycode;
extern volatile char frame_lo;
extern volatile char frame_hi;
extern volatile char sample_jiffy;
extern volatile char sample_frac;
extern volatile char pub_pending;
extern volatile char lost_pub;
extern volatile char lost_pub_hi;

extern volatile char act_end_line;
extern volatile char act_end_max;
extern volatile char bot_restore_line;
extern volatile char bot_restore_min;
extern volatile char bot_restore_max;
extern volatile char bot_strip_line;
extern volatile char bot_strip_max;
extern volatile char bot_exit_max;
extern volatile char bot_exit_wrap;
extern volatile char idle_lo;
extern volatile char idle_mid;
extern volatile char idle_hi;
#define WAIT_LOOP_CYCLES 15
extern volatile char level_frames;
extern volatile char lzo_frames;
extern volatile char fill_frames;

extern volatile char border_override;

void engine_init(void);
void wait_frame(void);
void spr_publish(void);
void level_draw(char maze, char pal);

void level_draw_begin(char maze, char pal);
void level_draw_end(void);

void gold_set(char r, char c, char state);

extern volatile char band_on;
extern void *band_a_vec;
extern volatile char tb_i, tb_n, tb_bline;
extern volatile char tb_a[8], tb_b[8], tb_col[8], tb_dly[8];
void title_bands(char on);

#include "logic.h"
#define ENGINE_NMI nmi_tick

#pragma compile("engine.c")

#endif
