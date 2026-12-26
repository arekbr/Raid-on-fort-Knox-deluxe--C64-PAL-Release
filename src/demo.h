#ifndef RFK_DEMO_H
#define RFK_DEMO_H

#define DEMO_STORE 0x6000u

extern volatile char demo_go;

void demo_install(void);
void demo_init(void);
void demo_start(void);
void demo_restore(void);
void demo_level(void);
void demo_pause(void);
void demo_death(char x);
void demo_frame(void);

#pragma compile("demo.c")

#endif
