#include "gfx.h"

#define Q 256
#define GROUND 56
#define PLAYER 28

struct obstacle { int32_t x; uint8_t type; };
struct runner {
    struct obstacle obstacles[4];
    int32_t height, vy, distance;
    uint16_t ticks;
    uint8_t wait;
    bool duck, launched;
};
_Static_assert(sizeof(struct runner) <= GAME_STATE_BYTES, "Runner state");

static void init(void *state, struct game *g)
{
    (void)g;
    struct runner *s = state;
    s->wait = 14;
}

static void input(void *state, struct game *g, const struct key_event *e)
{
    (void)g;
    struct runner *s = state;
    if ((e->key == UP || e->key == A) && e->action == PRESS) {
        s->launched = true;
        if (!s->height) {
            s->height = 1;
            s->vy = 708;
            feedback(FX_JUMP);
        }
    }
}

static struct bounds obstacle_bounds(const struct obstacle *o)
{
    int x = o->x / Q;
    if (o->type == 3) {
        return (struct bounds){x, 44, 9, 5};
    }
    return (struct bounds){x, o->type == 1 ? 48 : 46, o->type == 1 ? 5 : 9,
                          o->type == 1 ? 8 : 10};
}

static void update(void *state, struct game *g)
{
    struct runner *s = state;
    ++s->ticks;
    s->duck = !s->height && (g->held & KEY_MASK(DOWN));
    if (!s->launched) {
        return;
    }
    if (s->height) {
        s->height += s->vy;
        s->vy -= 42;
        if (s->height <= 0) {
            s->height = s->vy = 0;
        }
    }
    int speed = tick_period(g->difficulty, 235, 285, 335) + clamp_int(g->score / 6, 0, 410);
    if (s->distance < INT32_MAX - speed) {
        s->distance += speed;
    }
    g->score = s->distance / (3 * Q);
    unsigned h = s->duck ? 5 : 9;
    struct bounds player = {PLAYER + 1, GROUND - (int)h - s->height/Q, 7, h};
    struct obstacle *free = NULL;
    for (unsigned i = 0; i < ARRAY_LEN(s->obstacles); ++i) {
        struct obstacle *o = &s->obstacles[i];
        if (o->type) {
            o->x -= speed;
            if (overlap(player, obstacle_bounds(o))) {
                end_game(g, false);
                return;
            }
            if (o->x / Q < -10) {
                o->type = 0;
            }
        }
        if (!o->type) {
            free = o;
        }
    }
    if (s->wait) {
        --s->wait;
    }
    if (free && !s->wait) {
        free->x = 127 * Q;
        free->type = g->score < 22 ? 1 : 1 + random_below(g, 3);
        s->wait = 43 + random_below(g, 29);
    }
}

static void render(const void *state, const struct game *g, struct frame *f)
{
    const struct runner *s = state;
    gfx_score(f, g->score, "BEST", g->best);
    gfx_fill(f, 0, GROUND, OLED_W, 1, true);
    for (int x = -(s->distance / Q % 15); x < OLED_W; x += 15) {
        gfx_fill(f, x, 60, 4, 1, true);
    }
    for (int x = 12; x < OLED_W; x += 36) {
        gfx_fill(f, x, 18, 10, 1, true);
        gfx_fill(f, x + 3, 16, 4, 1, true);
    }
    for (unsigned i = 0; i < ARRAY_LEN(s->obstacles); ++i) {
        const struct obstacle *o = &s->obstacles[i];
        struct bounds b = obstacle_bounds(o);
        if (o->type == 3) {
            gfx_sprite(f, SP_FLIER, b.x, b.y, 1, true);
        } else if (o->type) {
            gfx_fill(f, b.x + 2, b.y, 2, b.h, true);
            gfx_fill(f, b.x, b.y + 2, b.w, 2, true);
            if (o->type == 2) {
                gfx_fill(f, b.x + 7, b.y + 2, 2, b.h - 2, true);
            }
        }
    }
    enum sprite_id sprite = s->duck ? SP_DUCK : s->height || (s->ticks / 5) % 2 ? SP_RUN : SP_RUN2;
    gfx_sprite(f, sprite, PLAYER, GROUND - (s->duck ? 5 : 9) - s->height/Q, 1, true);
    if (!s->launched) {
        gfx_text(f, 123, 43, "ACTION JUMP", 1, ALIGN_RIGHT, true);
    }
}

const struct game_ops runner_game = {
    "RIDGE RUNNER", {"UP OR ACTION TO JUMP", "HOLD DOWN TO DUCK", "JUMP SPIKES DUCK FLIERS"},
    sizeof(struct runner), init, input, update, render,
};
