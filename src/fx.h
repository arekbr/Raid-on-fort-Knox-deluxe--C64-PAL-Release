#ifndef RFK_FX_H
#define RFK_FX_H

void fx_reset(void);
void fx_glint_step(const char *drawn);
char fx_death_color(char dk);

#pragma compile("fx.c")

#endif
