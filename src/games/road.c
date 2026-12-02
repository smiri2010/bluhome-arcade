#include "gfx.h"

#define Q 256
#define CAR_Y 49

struct traffic { int32_t y; uint8_t lane, type; };
struct road {
    struct traffic vehicles[5];
    int32_t player, travelled, spawn_in;
    uint8_t scroll;
    bool tilt;
};
_Static_assert(sizeof(struct road) <= GAME_STATE_BYTES, "Road state");

static const int lane_x[] = { 38, 60, 84 };

static void init(void *state, struct game *g)
{
    struct road *s = state;
    s->player = 60 * Q;
    s->tilt = g->tilt_default;
    s->spawn_in = 15 * Q;
}

static void input(void *state, struct game *g, const struct key_event *e)
{
    struct road *s = state;
    if (e->key == A && e->action == PRESS) {
        if (g->motion_ok || s->tilt) {
            s->tilt = !s->tilt;
            feedback(FX_SELECT);
        } else {
            feedback(FX_HIT);
        }
    }
}

static void update(void *state, struct game *g)
{
    struct road *s = state;
    int dir = !!(g->held & KEY_MASK(RIGHT)) - !!(g->held & KEY_MASK(LEFT));
    int steer = dir * 600;
    if (!(g->held & (KEY_MASK(LEFT) | KEY_MASK(RIGHT))) && s->tilt && g->motion_ok) {
        steer = g->tilt_x * 5;
    }
    s->player = clamp_int(s->player + steer, 29 * Q, 91 * Q);
    int speed = tick_period(g->difficulty, 170, 208, 249) + clamp_int(g->score / 9, 0, 345);
    if (s->travelled < INT32_MAX - speed) {
        s->travelled += speed;
    }
    g->score = s->travelled / (2 * Q);
    s->scroll = s->travelled / Q % 9;
    s->spawn_in -= speed;
    struct traffic *empty = NULL;
    for (unsigned i = 0; i < ARRAY_LEN(s->vehicles); ++i) {
        struct traffic *v = &s->vehicles[i];
        if (v->type) {
            v->y += speed + (v->type == 2 ? 43 : 0);
            if (overlap((struct bounds){s->player/Q+1,CAR_Y+1,5,7},
                        (struct bounds){lane_x[v->lane]+1,v->y/Q+1,
                                        v->type == 2 ? 4 : 5, v->type == 2 ? 4 : 8})) {
                end_game(g, false);
                return;
            }
            if (v->y > OLED_H * Q) {
                v->type = 0;
            }
        }
        if (!v->type) {
            empty = v;
        }
    }
    if (empty && s->spawn_in <= 0) {
        empty->y = 7 * Q;
        empty->lane = random_below(g, ARRAY_LEN(lane_x));
        empty->type = random_below(g, 4) == 0 ? 2 : 1;
        s->spawn_in = (34 + random_below(g, 21)) * Q;
    }
}

static void render(const void *state, const struct game *g, struct frame *f)
{
    const struct road *s = state;
    gfx_fill(f, 27, 10, 1, 54, true);
    gfx_fill(f, 100, 10, 1, 54, true);
    for (int y = 4 + s->scroll; y < OLED_H; y += 9) {
        gfx_fill(f, 24, y, 2, 3, true);
        gfx_fill(f, 102, y, 2, 3, true);
        gfx_fill(f, 51, y, 1, 4, true);
        gfx_fill(f, 75, y, 1, 4, true);
    }
    for (unsigned i = 0; i < ARRAY_LEN(s->vehicles); ++i) {
        const struct traffic *v = &s->vehicles[i];
        if (v->type) {
            gfx_sprite(f, v->type == 2 ? SP_CONE : SP_CAR, lane_x[v->lane], v->y/Q, 1, true);
        }
    }
    gfx_sprite(f, SP_CAR, s->player / Q, CAR_Y, 1, true);
    gfx_fill(f, s->player / Q, CAR_Y + 10, 7, 1, true);
    gfx_fill(f, 0, 0, OLED_W, 10, false);
    gfx_header(f, "DIST", s->tilt ? (g->motion_ok ? "TILT ON" : "D-PAD") : "TILT OFF");
    gfx_number(f, 24, 2, g->score, 3, 1, ALIGN_LEFT);
    gfx_text(f, 12, 38, "SPD", 1, ALIGN_CENTER, true);
    gfx_number(f, 12, 46, 44 + clamp_int(g->score / 20, 0, 49), 2, 1, ALIGN_CENTER);
}

const struct game_ops road_game = {
    "NIGHT CIRCUIT", {"LEFT RIGHT STEER", "ACTION TO TOGGLE TILT", "AVOID TRAFFIC AND CONES"},
    sizeof(struct road), init, input, update, render,
};
