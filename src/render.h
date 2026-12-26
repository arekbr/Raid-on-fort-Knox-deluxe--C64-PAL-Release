#ifndef RFK_RENDER_H
#define RFK_RENDER_H

#include "logic.h"

extern volatile char rn_mode;
extern volatile char rn_dying;
extern volatile char rn_last;
extern volatile char rn_late;

void render_init(void);
void render_start(void);
void render_hide(void);
void render_frame(void);
void render_death_step(char x);
void gold_reset(void);
void gold_sync(void);
void gold_sync_all(void);

#pragma compile("render.c")

#endif
