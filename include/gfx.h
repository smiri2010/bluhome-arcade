#ifndef ARCADE_GFX_H
#define ARCADE_GFX_H

#include "arcade.h"

#define OLED_W 128
#define OLED_H 64
#define OLED_PAGES 8

struct frame { uint8_t data[OLED_PAGES][OLED_W]; };
enum align { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT };
enum sprite_id {
    SP_CABINET, SP_SNAKE, SP_SHIP, SP_DRONE, SP_DRONE2, SP_BLOCK,
    SP_BRICK, SP_WING, SP_WING2, SP_MAZE, SP_FLAG, SP_CAR, SP_CONE,
    SP_RUN, SP_RUN2, SP_DUCK, SP_FLIER, SP_RALLY, SP_HEART,
    SP_UP, SP_DOWN, SP_LEFT, SP_RIGHT
};

void gfx_clear(struct frame *);
void gfx_pixel(struct frame *, int x, int y, bool on);
void gfx_line(struct frame *, int x, int y, int ex, int ey, bool on);
void gfx_fill(struct frame *, int x, int y, int w, int h, bool on);
void gfx_box(struct frame *, int x, int y, int w, int h);
void gfx_circle(struct frame *, int x, int y, int radius);
void gfx_invert(struct frame *, int x, int y, int w, int h);
void gfx_sprite(struct frame *, enum sprite_id, int x, int y, unsigned scale, bool on);
void gfx_text(struct frame *, int x, int y, const char *, unsigned scale, enum align, bool on);
void gfx_number(struct frame *, int x, int y, uint32_t value, unsigned digits,
                unsigned scale, enum align);
void gfx_header(struct frame *, const char *left, const char *right);
void gfx_footer(struct frame *, const char *left, const char *right);
void gfx_score(struct frame *, uint32_t score, const char *right, unsigned value);
void gfx_icon(struct frame *, enum game_id, int x, int y, unsigned scale, bool on);

#endif
