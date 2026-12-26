#ifndef RFK_FLOW_H
#define RFK_FLOW_H

extern volatile char fl_run;
extern volatile char fl_page;
extern char fl_active;
extern unsigned fl_t;
enum { PAGE_TITLE, PAGE_HELP, PAGE_SCORES, PAGE_CREDITS, PAGE_COUNT };
extern unsigned fl_dur[PAGE_COUNT];
extern char fl_stage;
extern char rec_row[5][12];
extern volatile char fl_job;

void flow_newgame(void);
void flow_title(void);
void flow_idle(void);
void flow_stop(void);
void flow_intro(void);
void flow_bonus(void);
void flow_over(void);

#pragma compile("flow.c")

#endif
