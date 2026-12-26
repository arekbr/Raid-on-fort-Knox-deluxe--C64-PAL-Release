#ifndef THEMES_H
#define THEMES_H

#define THEME_COUNT 4
#define MAZE_CLASS_COUNT 12

static const unsigned char theme_bg[4] = {0, 0, 0, 0};
static const unsigned char theme_border[4] = {0, 0, 0, 0};

static const unsigned char theme_scr[4][MAZE_CLASS_COUNT] = {
    {0x92, 0x92, 0x9A, 0x90, 0x2A, 0x27, 0x20, 0x78, 0x78, 0x71, 0x70, 0x00},
    {0xBC, 0xBC, 0xBF, 0xB0, 0xCF, 0xC7, 0xC0, 0x78, 0x78, 0x71, 0x70, 0x00},
    {0x64, 0x64, 0x6F, 0x60, 0x4F, 0x47, 0x40, 0x78, 0x78, 0x71, 0x70, 0x00},
    {0x95, 0x95, 0x9D, 0x90, 0x5D, 0x57, 0x50, 0x78, 0x78, 0x71, 0x70, 0x00}
};

static const unsigned char theme_col[4][MAZE_CLASS_COUNT] = {
    {10, 0, 0, 0, 0, 8, 0, 1, 0, 0, 0, 0},
    {15, 0, 0, 0, 0, 8, 0, 1, 0, 0, 0, 0},
    {15, 0, 0, 0, 0, 8, 0, 1, 0, 0, 0, 0},
    {13, 0, 0, 0, 0, 8, 0, 1, 0, 0, 0, 0}
};

#define SPR_COL_MULTI1 0
#define SPR_COL_MULTI2 10
#define SPR_COL_THIEF 1
#define SPR_COL_THIEF_CARRY 7
#define SPR_COL_GUARD 14
#define SPR_COL_GUARD_ALARM 10

#endif
