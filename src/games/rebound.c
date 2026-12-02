#include "gfx.h"

#include <stdlib.h>

#define Q 256
#define ROWS 4
#define COLS 7
#define PADDLE_Y 56

struct rebound {
    uint8_t bricks[ROWS][COLS], left, level, lives, width;
    int16_t paddle;
    int32_t x, y, vx, vy;
    bool flying;
};
_Static_assert(sizeof(struct rebound) <= GAME_STATE_BYTES, "Rebound state");

static void layout(struct rebound *s, struct game *g)
{
    static const uint8_t mask[][ROWS] = {
        {0x7f,0x7f,0x63,0x00}, {0x08,0x1c,0x3e,0x7f},
        {0x55,0x2a,0x55,0x2a}, {0x7f,0x41,0x5d,0x77},
        {0x41,0x63,0x36,0x1c}, {0x77,0x14,0x77,0x14},
        {0x3e,0x63,0x49,0x36}, {0x7f,0x5d,0x77,0x3e},
    };
    s->left = 0;
    unsigned pattern = (s->level - 1) % ARRAY_LEN(mask);
    for (unsigned r = 0; r < ROWS; ++r) {
        for (unsigned c = 0; c < COLS; ++c) {
            bool filled = mask[pattern][r] & (1U << c);
            s->left += filled;
            s->bricks[r][c] = filled ? 1 + (s->level > 1 && (r + c) % 3 == 0) : 0;
        }
    }
    s->width = tick_period(g->difficulty, 26, 23, 20) - s->level / 2;
    s->flying = false;
}

static void init(void *state, struct game *g)
{
    struct rebound *s = state;
    s->lives = 3;
    s->level = 1;
    s->paddle = 52;
    layout(s, g);
}

static int speed(const struct rebound *s, struct game *g)
{
    return tick_period(g->difficulty, 355, 410, 460) + 36 * (s->level - 1);
}

static void input(void *state, struct game *g, const struct key_event *e)
{
    struct rebound *s = state;
    if (e->key == A && e->action == PRESS && !s->flying) {
        s->x = (s->paddle + s->width / 2) * Q;
        s->y = (PADDLE_Y - 2) * Q;
        s->vx = random_below(g, 2) ? 180 : -180;
        s->vy = -speed(s, g);
        s->flying = true;
        feedback(FX_SHOOT);
    }
}

static bool brick_hit(struct rebound *s, struct game *g, int ox, int oy)
{
    struct bounds ball = {s->x / Q, s->y / Q, 2, 2};
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            struct bounds brick = {6 + c * 17, 15 + r * 6, 14, 4};
            if (!s->bricks[r][c] || !overlap(ball, brick)) {
                continue;
            }
            if (oy / Q + 2 <= brick.y || oy / Q >= brick.y + brick.h) {
                s->y = oy;
                s->vy = -s->vy;
            } else {
                s->x = ox;
                s->vx = -s->vx;
            }
            if (--s->bricks[r][c] == 0) {
                --s->left;
                g->score += 10;
            } else {
                g->score += 3;
            }
            feedback(FX_PICKUP);
            return true;
        }
    }
    return false;
}

static void update(void *state, struct game *g)
{
    struct rebound *s = state;
    int move = !!(g->held & KEY_MASK(RIGHT)) - !!(g->held & KEY_MASK(LEFT));
    s->paddle = clamp_int(s->paddle + 2 * move, 2, OLED_W - s->width - 2);
    if (!s->flying) {
        return;
    }
    for (int step = 0; step < 4; ++step) {
        int ox = s->x, oy = s->y;
        s->x += s->vx / 4;
        s->y += s->vy / 4;
        if (s->x < 2 * Q || s->x > (OLED_W - 4) * Q) {
            s->x = clamp_int(s->x, 2 * Q, (OLED_W - 4) * Q);
            s->vx = -s->vx;
        }
        if (s->y < 13 * Q) {
            s->y = 13 * Q;
            s->vy = abs(s->vy);
        }
        if (s->vy > 0 && oy + 2 * Q <= PADDLE_Y * Q && s->y + 2 * Q >= PADDLE_Y * Q &&
            s->x / Q + 1 >= s->paddle && s->x / Q < s->paddle + s->width) {
            int offset = s->x / Q + 1 - (s->paddle + s->width / 2);
            s->vx = clamp_int(offset * 46, -570, 570);
            if (abs(s->vx) < 80) {
                s->vx = s->vx < 0 ? -80 : 80;
            }
            s->y = (PADDLE_Y - 2) * Q;
            s->vy = -speed(s, g);
            feedback(FX_SHOOT);
        }
        if (s->y >= 62 * Q) {
            s->flying = false;
            if (--s->lives == 0) {
                end_game(g, false);
            } else {
                feedback(FX_HIT);
            }
            return;
        }
        if (brick_hit(s, g, ox, oy) && !s->left) {
            g->score += 50 * s->level;
            if (s->level == 8) {
                end_game(g, true);
            } else {
                ++s->level;
                layout(s, g);
                feedback(FX_CLEAR);
            }
            return;
        }
    }
}

static void render(const void *state, const struct game *g, struct frame *f)
{
    const struct rebound *s = state;
    gfx_score(f, g->score, "LIVES", s->lives);
    gfx_box(f, 1, 11, 126, 52);
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            if (s->bricks[r][c] == 2) {
                gfx_box(f, 6 + c * 17, 15 + r * 6, 14, 4);
            } else if (s->bricks[r][c]) {
                gfx_fill(f, 6 + c * 17, 15 + r * 6, 14, 4, true);
            }
        }
    }
    gfx_fill(f, s->paddle, PADDLE_Y, s->width, 3, true);
    gfx_fill(f, s->paddle + 3, PADDLE_Y, s->width - 6, 1, false);
    gfx_fill(f, s->flying ? s->x / Q : s->paddle + s->width / 2,
             s->flying ? s->y / Q : PADDLE_Y - 2, 2, 2, true);
    if (!s->flying) {
        gfx_text(f, 123, 47, "ACTION SERVE", 1, ALIGN_RIGHT, true);
    }
}

const struct game_ops rebound_game = {
    "REBOUND", {"LEFT RIGHT PADDLE", "ACTION TO SERVE", "CLEAR 8 BRICK LAYOUTS"},
    sizeof(struct rebound), init, input, update, render,
};
