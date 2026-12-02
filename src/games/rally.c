#include "gfx.h"

#include <stdlib.h>

#define Q 256
#define TOP 13
#define BOTTOM 59
#define PAD 12
#define LEFT_EDGE 9
#define RIGHT_EDGE 117

struct rally {
    int32_t x, y, vx, vy, player, cpu;
    int16_t target;
    uint8_t points, rival, reaction, volley;
    bool playing, serve_right;
};
_Static_assert(sizeof(struct rally) <= GAME_STATE_BYTES, "Rally state");

static void init(void *state, struct game *g)
{
    (void)g;
    struct rally *s = state;
    s->x = 63 * Q;
    s->y = 36 * Q;
    s->player = s->cpu = 30 * Q;
    s->serve_right = true;
}

static void input(void *state, struct game *g, const struct key_event *e)
{
    struct rally *s = state;
    if (e->key == A && e->action == PRESS && !s->playing) {
        s->vx = s->serve_right ? 338 : -338;
        s->vy = (int)random_below(g, 201) - 100;
        s->playing = true;
        feedback(FX_SHOOT);
    }
}

static void point(struct rally *s, struct game *g, bool player)
{
    if (player) {
        ++s->points;
        feedback(FX_PICKUP);
    } else {
        ++s->rival;
        feedback(FX_HIT);
    }
    g->score = s->points * 10U + (s->points == 7 ? 7U - s->rival : 0U);
    if (s->points == 7 || s->rival == 7) {
        end_game(g, player);
    }
    s->playing = false;
    s->serve_right = player;
    s->x = 63 * Q;
    s->y = 36 * Q;
    s->volley = 0;
}

static void ai(struct rally *s, struct game *g)
{
    if (!s->reaction) {
        int error = tick_period(g->difficulty, 7, 4, 2);
        s->target = 30 * Q;
        if (s->playing && s->vx > 0) {
            int count = g->difficulty == HARD ? clamp_int((RIGHT_EDGE * Q - s->x) / s->vx, 0, 26)
                       : g->difficulty == NORMAL ? 9 : 3;
            int target = (s->y + count * s->vy) / Q;
            int span = BOTTOM - TOP;
            target = (target - TOP + span * 4) % (2 * span);
            target = target > span ? 2 * span - target : target;
            target += TOP - PAD / 2 + (int)random_below(g, 2 * error + 1) - error;
            s->target = clamp_int(target, TOP, BOTTOM - PAD + 2) * Q;
        }
        s->reaction = tick_period(g->difficulty, 15, 9, 5);
    }
    --s->reaction;
    int speed = tick_period(g->difficulty, 155, 240, 305);
    s->cpu += clamp_int(s->target - s->cpu, -speed, speed);
}

static void update(void *state, struct game *g)
{
    struct rally *s = state;
    int dy = !!(g->held & KEY_MASK(DOWN)) - !!(g->held & KEY_MASK(UP));
    s->player = clamp_int(s->player + dy * 390, TOP * Q, (BOTTOM - PAD + 2) * Q);
    ai(s, g);
    if (!s->playing) {
        return;
    }
    for (int step = 0; step < 4; ++step) {
        int ox = s->x;
        s->x += s->vx / 4;
        s->y += s->vy / 4;
        if (s->y < TOP * Q || s->y > BOTTOM * Q) {
            s->y = clamp_int(s->y, TOP * Q, BOTTOM * Q);
            s->vy = -s->vy;
        }
        int edge = s->vx < 0 ? LEFT_EDGE * Q : RIGHT_EDGE * Q;
        bool crossed = s->vx < 0 ? ox >= edge && s->x <= edge : ox <= edge && s->x >= edge;
        int paddle = s->vx < 0 ? s->player : s->cpu;
        if (crossed && s->y + Q >= paddle && s->y < paddle + PAD * Q) {
            int sign = s->vx < 0 ? 1 : -1;
            if (s->volley < 20) {
                ++s->volley;
            }
            s->vx = sign * (338 + 22 * s->volley);
            s->vy = clamp_int((s->y - paddle) / 4 - PAD * Q / 8, -430, 430);
            s->x = edge;
            feedback(FX_SHOOT);
        } else if (s->x < 0 || s->x >= (OLED_W - 1) * Q) {
            point(s, g, s->x > 0);
            return;
        }
    }
}

static void render(const void *state, const struct game *g, struct frame *f)
{
    (void)g;
    const struct rally *s = state;
    gfx_header(f, "YOU", NULL);
    gfx_number(f, 25, 2, s->points, 1, 1, ALIGN_LEFT);
    gfx_text(f, 102, 2, "CPU", 1, ALIGN_LEFT, true);
    gfx_number(f, 125, 2, s->rival, 1, 1, ALIGN_RIGHT);
    gfx_fill(f, 0, 11, OLED_W, 1, true);
    gfx_fill(f, 0, 62, OLED_W, 1, true);
    for (int y = 15; y < 54; y += 5) {
        gfx_fill(f, 63, y, 1, 2, true);
    }
    gfx_fill(f, 6, s->player / Q, 2, PAD, true);
    gfx_fill(f, 119, s->cpu / Q, 2, PAD, true);
    gfx_fill(f, s->x / Q, s->y / Q, 2, 2, true);
    if (s->playing) {
        gfx_text(f, 64, 55, "TO 7", 1, ALIGN_CENTER, true);
    } else {
        gfx_text(f, 116, 55, "ACTION SERVE", 1, ALIGN_RIGHT, true);
    }
}

const struct game_ops rally_game = {
    "VECTOR RALLY", {"UP DOWN PADDLE", "ACTION TO SERVE", "FIRST TO 7 WINS"},
    sizeof(struct rally), init, input, update, render,
};
