#include "gfx.h"

#define Q 256
#define GATE_WIDTH 15
#define PLAYER_X 34

struct gate { int32_t x; int8_t center; uint8_t gap; bool scored, active; };
struct wing {
    struct gate gates[3];
    int32_t y, vy;
    uint16_t ticks;
    int8_t last_center;
    bool flying;
};
_Static_assert(sizeof(struct wing) <= GAME_STATE_BYTES, "Wing state");

static void spawn(struct wing *s, struct game *g, struct gate *gate, int x)
{
    int spread = (int)random_below(g, 27) - 13;
    s->last_center = clamp_int(s->last_center + spread, 26, 44);
    int gap = tick_period(g->difficulty, 27, 24, 22);
    *gate = (struct gate){
        .x = x * Q, .center = s->last_center,
        .gap = clamp_int(gap - (int)(g->score / 5), 17, gap), .active = true,
    };
}

static void init(void *state, struct game *g)
{
    struct wing *s = state;
    s->y = 32 * Q;
    s->last_center = 34;
    spawn(s, g, &s->gates[0], 95);
}

static void input(void *state, struct game *g, const struct key_event *e)
{
    (void)g;
    struct wing *s = state;
    if (e->key == A && e->action == PRESS) {
        s->flying = true;
        s->vy = -425;
        feedback(FX_JUMP);
    }
}

static void update(void *state, struct game *g)
{
    struct wing *s = state;
    ++s->ticks;
    if (!s->flying) {
        return;
    }
    s->vy = clamp_int(s->vy + 20, -500, 640);
    s->y += s->vy;
    int y = s->y / Q;
    if (y < 11 || y + 6 >= 60) {
        end_game(g, false);
        return;
    }
    int speed = tick_period(g->difficulty, 192, 230, 264) + g->score * 5;
    speed = clamp_int(speed, 190, 415);
    int furthest = 0;
    struct gate *vacancy = NULL;
    for (unsigned i = 0; i < ARRAY_LEN(s->gates); ++i) {
        struct gate *gate = &s->gates[i];
        if (gate->active) {
            gate->x -= speed;
            int x = gate->x / Q;
            int top = gate->center - gate->gap / 2;
            if (x < PLAYER_X + 8 && x + GATE_WIDTH + 1 > PLAYER_X &&
                (y < top || y + 6 > top + gate->gap)) {
                end_game(g, false);
                return;
            }
            if (!gate->scored && x + GATE_WIDTH < PLAYER_X) {
                gate->scored = true;
                ++g->score;
                feedback(FX_PICKUP);
            }
            if (x > furthest) {
                furthest = x;
            }
            gate->active = x + GATE_WIDTH >= 0;
        }
        if (!gate->active) {
            vacancy = gate;
        }
    }
    if (vacancy && furthest <= 74) {
        spawn(s, g, vacancy, OLED_W);
    }
}

static void render(const void *state, const struct game *g, struct frame *f)
{
    const struct wing *s = state;
    gfx_score(f, g->score, "BEST", g->best);
    gfx_fill(f, 0, 60, OLED_W, 1, true);
    gfx_sprite(f, (s->ticks / 4) % 2 ? SP_WING : SP_WING2, PLAYER_X, s->y / Q, 1, true);
    gfx_fill(f, PLAYER_X - 5, s->y / Q + 3, 3, 1, true);
    for (unsigned i = 0; i < ARRAY_LEN(s->gates); ++i) {
        const struct gate *gate = &s->gates[i];
        if (gate->active) {
            int x = gate->x / Q, top = gate->center - gate->gap / 2;
            int bottom = top + gate->gap;
            gfx_box(f, x, 9, GATE_WIDTH, top - 9);
            gfx_box(f, x, bottom, GATE_WIDTH, 61 - bottom);
            gfx_fill(f, x - 1, top - 2, GATE_WIDTH + 2, 2, true);
            gfx_fill(f, x - 1, bottom, GATE_WIDTH + 2, 2, true);
            for (int y = 13; y < top - 3; y += 3) {
                gfx_pixel(f, x + 4, y, true);
            }
            for (int y = bottom + 4; y < 58; y += 3) {
                gfx_pixel(f, x + 4, y, true);
            }
        }
    }
    if (!s->flying) {
        gfx_text(f, 90, 51, "ACTION FLAP", 1, ALIGN_RIGHT, true);
    }
}

const struct game_ops wing_game = {
    "WING RELAY", {"TAP ACTION TO FLAP", "FLY THROUGH THE GATES", "EACH GATE SCORES"},
    sizeof(struct wing), init, input, update, render,
};
