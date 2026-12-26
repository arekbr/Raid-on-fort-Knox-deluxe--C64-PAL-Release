#ifndef TITLE_H
#define TITLE_H

#define TITLE_BORDER 0
#define TITLE_BG_COUNT 5

static const unsigned char title_bg_lines[TITLE_BG_COUNT][2] = {
    {0, 0},
    {62, 6},
    {88, 4},
    {104, 10},
    {112, 0}
};

#define TITLE_BLANK_Y 184

#define TITLE_SPOT_COUNT 6
#define TITLE_SPOT_GUARD_L 0
#define TITLE_SPOT_GUARD_R 1
#define TITLE_SPOT_THIEF 2
#define TITLE_SPOT_FLARE_F 3
#define TITLE_SPOT_FLARE_K 4
#define TITLE_SPOT_FLARE_X 5
static const unsigned int  title_spot_x[TITLE_SPOT_COUNT]  = {40, 244, 70, 16, 162, 290};
static const unsigned int  title_spot_x2[TITLE_SPOT_COUNT] = {76, 280, 230, 16, 162, 290};
static const unsigned char title_spot_y[TITLE_SPOT_COUNT]  = {97, 97, 156, 20, 20, 20};

#endif
