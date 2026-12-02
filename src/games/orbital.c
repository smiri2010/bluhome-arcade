#include "gfx.h"

#define COLS 7
#define ROWS 3
#define SHIP_Y 52

struct shot { int16_t x, y; bool active; };
struct burst { uint8_t x, y, ttl; };
struct orbital {
    struct shot player[4], enemy[6];
    struct burst bursts[8];
    uint8_t alive[ROWS], lives, wave, march, shoot, fire, guard, hold, particles;
    int16_t player_x, fleet_x, fleet_y;
    int8_t direction;
    bool trigger;
};
_Static_assert(sizeof(struct orbital) <= GAME_STATE_BYTES, "Orbital state");

static void wave(struct orbital *s)
{
    static const uint8_t patterns[][ROWS] = {
        {0x7f,0x7f,0x00}, {0x77,0x7f,0x22}, {0x7f,0x55,0x49}, {0x77,0x6b,0x7f},
    };
    for (unsigned i = 0; i < ROWS; ++i) {
        s->alive[i] = patterns[(s->wave - 1) % ARRAY_LEN(patterns)][i];
    }
    s->fleet_x = 10;
    s->fleet_y = 13;
    s->direction = 1;
    s->shoot = 45;
    s->hold = 22;
    for (unsigned i = 0; i < ARRAY_LEN(s->player); ++i) {
        s->player[i].active = false;
    }
    for (unsigned i = 0; i < ARRAY_LEN(s->enemy); ++i) {
        s->enemy[i].active = false;
    }
}

static void init(void *state, struct game *g)
{
    (void)g;
    struct orbital *s = state;
    s->lives = 3;
    s->wave = 1;
    s->player_x = 59;
    wave(s);
}

static void input(void *state, struct game *g, const struct key_event *e)
{
    (void)g;
    struct orbital *s = state;
    if (e->key == A && e->action == PRESS) {
        s->trigger = true;
    }
}

static void add_burst(struct orbital *s, int x, int y)
{
    s->bursts[s->particles++ % ARRAY_LEN(s->bursts)] = (struct burst){x,y,12};
}

static void hit(struct orbital *s, struct game *g, bool invasion)
{
    if (!invasion && s->guard) {
        return;
    }
    add_burst(s, s->player_x + 4, SHIP_Y + 3);
    if (--s->lives == 0) {
        end_game(g, false);
        return;
    }
    feedback(FX_HIT);
    s->guard = 60;
    s->player_x = 59;
    if (invasion) {
        s->fleet_y = 13;
        for (unsigned i = 0; i < ARRAY_LEN(s->enemy); ++i) {
            s->enemy[i].active = false;
        }
    }
}

static void player_shots(struct orbital *s, struct game *g)
{
    for (unsigned i = 0; i < ARRAY_LEN(s->player); ++i) {
        struct shot *shot = &s->player[i];
        if (!shot->active) {
            continue;
        }
        int old_y = shot->y;
        shot->y -= 3;
        for (int row = ROWS - 1; row >= 0 && shot->active; --row) {
            for (unsigned col = 0; col < COLS; ++col) {
                int x = s->fleet_x + (int)col * 15, y = s->fleet_y + row * 10;
                if ((s->alive[row] & (1U << col)) &&
                    shot->x >= x && shot->x < x + 9 && shot->y < y + 7 && old_y + 3 > y) {
                    s->alive[row] &= ~(1U << col);
                    shot->active = false;
                    add_burst(s, x + 4, y + 3);
                    g->score += 10 * (ROWS - row);
                    feedback(FX_PICKUP);
                    break;
                }
            }
        }
        if (shot->y < 10) {
            shot->active = false;
        }
    }
}

static void fire_enemy(struct orbital *s, struct game *g)
{
    struct shot *available = NULL;
    for (unsigned i = 0; i < ARRAY_LEN(s->enemy); ++i) {
        if (!s->enemy[i].active) {
            available = &s->enemy[i];
            break;
        }
    }
    uint8_t eligible = s->alive[0] | s->alive[1] | s->alive[2];
    if (!available || !eligible) {
        return;
    }
    unsigned col = random_below(g, COLS);
    while (!(eligible & (1U << col))) {
        col = (col + 1) % COLS;
    }
    int row = ROWS - 1;
    while (!(s->alive[row] & (1U << col))) {
        --row;
    }
    *available = (struct shot){s->fleet_x + (int)col * 15 + 4, s->fleet_y + row * 10 + 6, true};
}

static void update(void *state, struct game *g)
{
    struct orbital *s = state;
    int dx = !!(g->held & KEY_MASK(RIGHT)) - !!(g->held & KEY_MASK(LEFT));
    s->player_x = clamp_int(s->player_x + 2 * dx, 1, OLED_W - 10);
    for (unsigned i = 0; i < ARRAY_LEN(s->bursts); ++i) {
        if (s->bursts[i].ttl) {
            --s->bursts[i].ttl;
        }
    }
    if (s->hold) {
        --s->hold;
        return;
    }
    if (s->guard) {
        --s->guard;
    }
    if (s->fire) {
        --s->fire;
    }
    if (!s->fire && (s->trigger || (g->held & KEY_MASK(A)))) {
        for (unsigned i = 0; i < ARRAY_LEN(s->player); ++i) {
            if (!s->player[i].active) {
                s->player[i] = (struct shot){s->player_x + 4, SHIP_Y - 2, true};
                s->fire = 8;
                feedback(FX_SHOOT);
                break;
            }
        }
    }
    s->trigger = false;
    player_shots(s, g);
    uint8_t all = s->alive[0] | s->alive[1] | s->alive[2];
    if (!all) {
        g->score += 100U * s->wave;
        if (s->wave == 20) {
            end_game(g, true);
        } else {
            ++s->wave;
            wave(s);
            feedback(FX_CLEAR);
        }
        return;
    }
    int base = tick_period(g->difficulty, 13, 10, 8);
    unsigned march = clamp_int(base - s->wave / 3 - (__builtin_popcount(all) < 3), 3, base);
    if (++s->march >= march) {
        s->march = 0;
        unsigned left = 0, right = COLS - 1;
        while (!(all & (1U << left))) {
            ++left;
        }
        while (!(all & (1U << right))) {
            --right;
        }
        int next = s->fleet_x + s->direction * 2;
        if (next + (int)left * 15 < 1 || next + (int)right * 15 + 9 >= OLED_W) {
            s->direction = -s->direction;
            s->fleet_y += 4;
            int bottom = s->alive[2] ? 2 : s->alive[1] ? 1 : 0;
            if (s->fleet_y + bottom * 10 + 7 >= SHIP_Y) {
                hit(s, g, true);
                return;
            }
        } else {
            s->fleet_x = next;
        }
    }
    if (--s->shoot == 0) {
        fire_enemy(s, g);
        int delay = tick_period(g->difficulty, 48, 38, 29);
        s->shoot = clamp_int(delay - s->wave, 15, delay) + random_below(g, 12);
    }
    for (unsigned i = 0; i < ARRAY_LEN(s->enemy); ++i) {
        struct shot *shot = &s->enemy[i];
        if (shot->active) {
            shot->y += g->difficulty == HARD ? 2 : 1;
            if (shot->y > 59) {
                shot->active = false;
            } else if (shot->y + 3 >= SHIP_Y && !s->guard &&
                       shot->x >= s->player_x && shot->x < s->player_x + 9) {
                shot->active = false;
                hit(s, g, false);
                break;
            }
        }
    }
}

static void render(const void *state, const struct game *g, struct frame *f)
{
    const struct orbital *s = state;
    gfx_score(f, g->score, "WAVE", s->wave);
    for (unsigned row = 0; row < ROWS; ++row) {
        for (unsigned col = 0; col < COLS; ++col) {
            if (s->alive[row] & (1U << col)) {
                gfx_sprite(f, (row + (s->fleet_x / 4)) % 2 ? SP_DRONE : SP_DRONE2,
                           s->fleet_x + (int)col * 15, s->fleet_y + (int)row * 10, 1, true);
            }
        }
    }
    for (unsigned i = 0; i < ARRAY_LEN(s->player); ++i) {
        if (s->player[i].active) {
            gfx_fill(f, s->player[i].x, s->player[i].y, 1, 3, true);
        }
    }
    for (unsigned i = 0; i < ARRAY_LEN(s->enemy); ++i) {
        if (s->enemy[i].active) {
            gfx_fill(f, s->enemy[i].x, s->enemy[i].y, 1, 3, true);
            gfx_pixel(f, s->enemy[i].x + 1, s->enemy[i].y + 2, true);
        }
    }
    if (!s->guard || (s->guard / 4) % 2) {
        gfx_sprite(f, SP_SHIP, s->player_x, SHIP_Y, 1, true);
    }
    for (unsigned i = 0; i < ARRAY_LEN(s->bursts); ++i) {
        const struct burst *b = &s->bursts[i];
        if (b->ttl) {
            gfx_circle(f, b->x, b->y, 1 + (12 - b->ttl) / 3);
        }
    }
    for (unsigned i = 0; i < s->lives; ++i) {
        gfx_sprite(f, SP_HEART, 3 + 6 * i, 53, 1, true);
    }
    gfx_fill(f, 0, 60, OLED_W, 1, true);
}

const struct game_ops orbital_game = {
    "ORBITAL GUARD", {"LEFT RIGHT MOVE", "TAP/HOLD ACTION TO FIRE", "CLEAR THE DRONE WAVES"},
    sizeof(struct orbital), init, input, update, render,
};
