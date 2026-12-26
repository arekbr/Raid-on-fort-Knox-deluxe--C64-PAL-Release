#ifndef RFK_HUD_H
#define RFK_HUD_H

#define HUD_SPLASH 0
#define HUD_TITLE 1
#define HUD_GAME 2
#define HUD_BONUS 3
#define HUD_OVER 4

void hud_init(void);
void hud_mode(char mode);
const unsigned char *hud_font(void);
void hud_frame(void);

#pragma compile("hud.c")

#endif
