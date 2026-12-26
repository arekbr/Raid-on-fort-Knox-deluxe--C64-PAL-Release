#ifndef RFK_TITLE_H
#define RFK_TITLE_H

extern volatile char title_on;

void title_enter(void);
void title_frame(void);
void title_leave(void);

#pragma compile("title.c")

#endif
