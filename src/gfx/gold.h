#ifndef GOLD_H
#define GOLD_H

#define GOLD_STATE_FULL 0
#define GOLD_STATE_HALF 1
#define GOLD_STATE_EMPTY 2
#define GOLD_ROWS 3
#define GOLD_PATCH_BYTES 20
#define GOLD_PATCH_OFFSET(vrow, state) (((vrow) * 3 + (state)) * GOLD_PATCH_BYTES)
static const unsigned char gold_row_to_vrow_[24] = {0,0,0,0,0,0,0,0,0,0,0,1,0,2,0,0,0,0,0,0,0,0,0,0};

#define GOLD_YTOP(r) (6 + ((r) - 1) * 10)
#define GOLD_BMP_ADDR(c, r, l) (0x6000u + (((GOLD_YTOP(r) + (l)) >> 3) * 320u) + (((c) - 1) * 16u) + ((GOLD_YTOP(r) + (l)) & 7))

#define GLINT_N 4
static const unsigned char glint_line[4] = {6, 5, 6, 5};
static const unsigned char glint_hb[4] = {0, 0, 1, 1};
static const unsigned char glint_mask[4] = {0x3F, 0xF3, 0x3F, 0xF3};
static const unsigned char glint_bits[2][4] = {{0xC0, 0x0C, 0xC0, 0x0C}, {0xC0, 0x0C, 0xC0, 0x0C}};

#endif
