#include "gfx.h"

#include <stdlib.h>
#include <string.h>

static const uint8_t capitals[][5] = {
    {2,5,7,5,5}, {6,5,6,5,6}, {3,4,4,4,3}, {6,5,5,5,6}, {7,4,6,4,7},
    {7,4,6,4,4}, {3,4,5,5,3}, {5,5,7,5,5}, {7,2,2,2,7}, {1,1,1,5,2},
    {5,5,6,5,5}, {4,4,4,4,7}, {5,7,7,5,5}, {5,7,7,7,5}, {2,5,5,5,2},
    {6,5,6,4,4}, {2,5,5,3,1}, {6,5,6,5,5}, {3,4,2,1,6}, {7,2,2,2,2},
    {5,5,5,5,7}, {5,5,5,5,2}, {5,5,7,7,5}, {5,5,2,5,5}, {5,5,2,2,2},
    {7,1,2,4,7},
};
static const uint8_t digits[][5] = {
    {7,5,5,5,7}, {2,6,2,2,7}, {6,1,7,4,7}, {6,1,3,1,6}, {5,5,7,1,1},
    {7,4,6,1,6}, {3,4,7,5,7}, {7,1,2,2,2}, {7,5,7,5,7}, {7,5,7,1,6},
};
static const uint8_t symbols[][5] = {
    {0,0,7,0,0}, {0,0,0,0,2}, {0,2,0,2,0}, {1,1,2,4,4},
    {1,2,4,2,1}, {4,2,1,2,4}, {0,2,7,2,0}, {0,0,0,0,0},
};

struct sprite { uint8_t w, h; uint16_t row[9]; };
static const struct sprite sprites[] = {
    [SP_CABINET] = {9,9,{0x0fe,0x183,0x155,0x17d,0x183,0x129,0x1ff,0x101,0x183}},
    [SP_SNAKE] = {9,8,{0x1ff,0x105,0x167,0x160,0x100,0x1fc,0x004,0x007}},
    [SP_SHIP] = {9,7,{0x010,0x038,0x028,0x0ba,0x1ff,0x1bb,0x111}},
    [SP_DRONE] = {9,7,{0x044,0x028,0x0fe,0x1ab,0x1ff,0x145,0x028}},
    [SP_DRONE2] = {9,6,{0x038,0x0fe,0x1d7,0x17d,0x0fe,0x044}},
    [SP_BLOCK] = {8,8,{0x38,0x28,0xee,0x82,0xee,0x28,0x38,0}},
    [SP_BRICK] = {9,8,{0x1ff,0x1ff,0,0x070,0x050,0x070,0,0x07c}},
    [SP_WING] = {9,6,{0x010,0x03c,0x136,0x1ff,0x0fc,0x030}},
    [SP_WING2] = {9,6,{0x090,0x0bc,0x0b6,0x1ff,0x0fc,0x030}},
    [SP_MAZE] = {9,9,{0x1ff,0x101,0x17d,0x145,0x155,0x155,0x1d5,0x101,0x1ff}},
    [SP_FLAG] = {6,6,{0x3e,0x2c,0x3e,0x20,0x20,0x38}},
    [SP_CAR] = {7,9,{0x1c,0x3e,0x22,0x7f,0x6b,0x2a,0x7f,0x63,0x1c}},
    [SP_CONE] = {5,5,{4,4,14,10,31}},
    [SP_RUN] = {9,9,{0x00e,0x01b,0x03e,0x13c,0x1f8,0x0fa,0x07c,0x042,0x060}},
    [SP_RUN2] = {9,9,{0x00e,0x01b,0x03e,0x13c,0x1f8,0x0fa,0x07c,0x00c,0x018}},
    [SP_DUCK] = {9,5,{0x00e,0x03b,0x1fe,0x0fc,0x048}},
    [SP_FLIER] = {9,5,{0x004,0x10f,0x19e,0x0fc,0x038}},
    [SP_RALLY] = {9,8,{0x111,0x111,0x101,0x120,0x111,0x011,0x101,0x111}},
    [SP_HEART] = {5,5,{10,31,31,14,4}},
    [SP_UP] = {7,7,{8,28,62,107,8,8,8}},
    [SP_DOWN] = {7,7,{8,8,8,107,62,28,8}},
    [SP_LEFT] = {7,7,{8,24,48,127,48,24,8}},
    [SP_RIGHT] = {7,7,{8,12,6,127,6,12,8}},
};

void gfx_clear(struct frame *f)
{
    memset(f, 0, sizeof(*f));
}

void gfx_pixel(struct frame *f, int x, int y, bool on)
{
    if ((unsigned)x >= OLED_W || (unsigned)y >= OLED_H) {
        return;
    }

    uint8_t *byte = &f->data[y / 8][x];
    uint8_t bit = 1U << (y % 8);
    if (on) {
        *byte |= bit;
    } else {
        *byte &= ~bit;
    }
}

void gfx_fill(struct frame *f, int x, int y, int w, int h, bool on)
{
    int right = clamp_int(x + w, 0, OLED_W);
    int bottom = clamp_int(y + h, 0, OLED_H);
    x = clamp_int(x, 0, OLED_W);
    y = clamp_int(y, 0, OLED_H);
    if (x >= right || y >= bottom) {
        return;
    }

    for (int page = y / 8; page <= (bottom - 1) / 8; ++page) {
        int first = clamp_int(y - page * 8, 0, 8);
        int last = clamp_int(bottom - page * 8, 0, 8);
        uint8_t mask = ((1U << last) - 1U) & ~((1U << first) - 1U);
        uint8_t *start = &f->data[page][x];
        if (mask == UINT8_MAX) {
            memset(start, on ? UINT8_MAX : 0, right - x);
        } else {
            for (int c = 0; c < right - x; ++c) {
                start[c] = on ? start[c] | mask : start[c] & ~mask;
            }
        }
    }
}

void gfx_line(struct frame *f, int x, int y, int ex, int ey, bool on)
{
    int dx = abs(ex - x), dy = -abs(ey - y);
    int sx = x < ex ? 1 : -1, sy = y < ey ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        gfx_pixel(f, x, y, on);
        if (x == ex && y == ey) {
            break;
        }
        int twice = 2 * error;
        if (twice >= dy) {
            error += dy;
            x += sx;
        }
        if (twice <= dx) {
            error += dx;
            y += sy;
        }
    }
}

void gfx_box(struct frame *f, int x, int y, int w, int h)
{
    gfx_fill(f, x, y, w, 1, true);
    gfx_fill(f, x, y + h - 1, w, 1, true);
    gfx_fill(f, x, y + 1, 1, h - 2, true);
    gfx_fill(f, x + w - 1, y + 1, 1, h - 2, true);
}

void gfx_circle(struct frame *f, int cx, int cy, int radius)
{
    int y = radius, error = 1 - radius;
    for (int x = 0; x <= y; ++x) {
        gfx_pixel(f, cx+x, cy+y, true); gfx_pixel(f, cx-x, cy+y, true);
        gfx_pixel(f, cx+x, cy-y, true); gfx_pixel(f, cx-x, cy-y, true);
        gfx_pixel(f, cx+y, cy+x, true); gfx_pixel(f, cx-y, cy+x, true);
        gfx_pixel(f, cx+y, cy-x, true); gfx_pixel(f, cx-y, cy-x, true);
        if (error >= 0) {
            error -= 2 * --y;
        }
        error += 2 * x + 3;
    }
}

void gfx_invert(struct frame *f, int x, int y, int w, int h)
{
    int end_y = clamp_int(y + h, 0, OLED_H);
    int end_x = clamp_int(x + w, 0, OLED_W);
    for (int row = clamp_int(y, 0, OLED_H); row < end_y; ++row) {
        for (int col = clamp_int(x, 0, OLED_W); col < end_x; ++col) {
            f->data[row / 8][col] ^= 1U << (row % 8);
        }
    }
}

void gfx_sprite(struct frame *f, enum sprite_id id, int x, int y, unsigned scale, bool on)
{
    const struct sprite *sprite = &sprites[id];
    for (unsigned r = 0; r < sprite->h; ++r) {
        for (unsigned c = 0; c < sprite->w; ++c) {
            if (sprite->row[r] & (1U << (sprite->w - 1U - c))) {
                int px = x + (int)(c * scale), py = y + (int)(r * scale);
                if (scale == 1) {
                    gfx_pixel(f, px, py, on);
                } else {
                    gfx_fill(f, px, py, scale, scale, on);
                }
            }
        }
    }
}

static const uint8_t *glyph(char c)
{
    if (c >= 'A' && c <= 'Z') {
        return capitals[c - 'A'];
    }
    if (c >= '0' && c <= '9') {
        return digits[c - '0'];
    }
    const char *punctuation = "-.:/<>+ ";
    const char *symbol = strchr(punctuation, c);
    return symbols[symbol ? symbol - punctuation : 7];
}

void gfx_text(struct frame *f, int x, int y, const char *s, unsigned scale,
              enum align align, bool on)
{
    if (!s || !*s) {
        return;
    }
    int width = (int)(4 * strlen(s) - 1) * (int)scale;
    x -= align == ALIGN_CENTER ? width / 2 : align == ALIGN_RIGHT ? width : 0;
    for (; *s; ++s, x += 4 * (int)scale) {
        const uint8_t *rows = glyph(*s);
        for (int r = 0; r < 5; ++r) {
            for (int c = 0; c < 3; ++c) {
                if (rows[r] & (4U >> c)) {
                    int px = x + c * (int)scale, py = y + r * (int)scale;
                    if (scale == 1) {
                        gfx_pixel(f, px, py, on);
                    } else {
                        gfx_fill(f, px, py, scale, scale, on);
                    }
                }
            }
        }
    }
}

void gfx_number(struct frame *f, int x, int y, uint32_t value, unsigned count,
                unsigned scale, enum align align)
{
    char buffer[11];
    unsigned i = 10;
    buffer[i] = '\0';
    do {
        buffer[--i] = '0' + value % 10U;
        value /= 10U;
    } while (i && (value || (10U - i < count)));
    gfx_text(f, x, y, &buffer[i], scale, align, true);
}

void gfx_header(struct frame *f, const char *left, const char *right)
{
    gfx_text(f, 3, 2, left, 1, ALIGN_LEFT, true);
    gfx_text(f, 125, 2, right, 1, ALIGN_RIGHT, true);
    gfx_fill(f, 0, 9, OLED_W, 1, true);
}

void gfx_footer(struct frame *f, const char *left, const char *right)
{
    gfx_fill(f, 0, 54, OLED_W, 1, true);
    gfx_text(f, 3, 57, left, 1, ALIGN_LEFT, true);
    gfx_text(f, 125, 57, right, 1, ALIGN_RIGHT, true);
}

void gfx_score(struct frame *f, uint32_t score, const char *right, unsigned value)
{
    gfx_header(f, "SCORE", NULL);
    gfx_number(f, 28, 2, score, 3, 1, ALIGN_LEFT);
    gfx_text(f, 87, 2, right, 1, ALIGN_LEFT, true);
    gfx_number(f, 125, 2, value, 1, 1, ALIGN_RIGHT);
}

void gfx_icon(struct frame *f, enum game_id id, int x, int y, unsigned scale, bool on)
{
    static const enum sprite_id icons[] = {
        SP_SNAKE, SP_SHIP, SP_BLOCK, SP_BRICK, SP_WING, SP_MAZE,
        SP_CAR, SP_RUN, SP_RALLY, SP_UP,
    };
    gfx_sprite(f, icons[id], x, y, scale, on);
}
