#include "gfx.h"

#define COLS 30
#define ROWS 12
#define CELLS (COLS * ROWS)

struct snake {
    uint16_t body[CELLS], head, size, food;
    uint8_t occupied[(CELLS + 7) / 8];
    enum key facing, turns[2];
    uint8_t queued, elapsed, period;
};
_Static_assert(sizeof(struct snake) <= GAME_STATE_BYTES, "Snake state");

static bool occupied(const struct snake *s, unsigned cell)
{
    return s->occupied[cell / 8] & (1U << (cell % 8));
}

static void mark(struct snake *s, unsigned cell, bool used)
{
    uint8_t bit = 1U << (cell % 8);
    uint8_t *byte = &s->occupied[cell / 8];
    *byte = used ? *byte | bit : *byte & ~bit;
}

static void food(struct snake *s, struct game *g)
{
    unsigned free_index = random_below(g, CELLS - s->size);
    for (unsigned i = 0; i < CELLS; ++i) {
        if (!occupied(s, i) && free_index-- == 0) {
            s->food = i;
            return;
        }
    }
}

static void init(void *state, struct game *g)
{
    struct snake *s = state;
    s->size = 4;
    s->head = s->size - 1;
    s->facing = RIGHT;
    s->period = tick_period(g->difficulty, 13, 10, 8);
    for (unsigned i = 0; i < s->size; ++i) {
        s->body[i] = 6 * COLS + 4 + i;
        mark(s, s->body[i], true);
    }
    food(s, g);
}

static void input(void *state, struct game *g, const struct key_event *e)
{
    (void)g;
    struct snake *s = state;
    if (e->action != PRESS || e->key > RIGHT || s->queued == ARRAY_LEN(s->turns)) {
        return;
    }
    enum key last = s->queued ? s->turns[s->queued - 1] : s->facing;
    if (last != e->key && (last ^ 1) != e->key) {
        s->turns[s->queued++] = e->key;
    }
}

static void update(void *state, struct game *g)
{
    struct snake *s = state;
    if (++s->elapsed < s->period) {
        return;
    }
    s->elapsed = 0;
    if (s->queued) {
        s->facing = s->turns[0];
        s->turns[0] = s->turns[1];
        --s->queued;
    }
    static const int8_t dx[] = {0,0,-1,1}, dy[] = {-1,1,0,0};
    int cell = s->body[s->head];
    int x = cell % COLS + dx[s->facing], y = cell / COLS + dy[s->facing];
    if ((unsigned)x >= COLS || (unsigned)y >= ROWS) {
        end_game(g, false);
        return;
    }
    unsigned next = y * COLS + x;
    unsigned tail = (s->head + CELLS + 1 - s->size) % CELLS;
    bool eats = next == s->food;
    if (occupied(s, next) && (eats || next != s->body[tail])) {
        end_game(g, false);
        return;
    }
    if (eats) {
        ++s->size;
        g->score += 2;
        if (s->size % 4 == 0 && s->period > 4) {
            --s->period;
        }
        feedback(FX_PICKUP);
    } else {
        mark(s, s->body[tail], false);
    }
    s->head = (s->head + 1) % CELLS;
    s->body[s->head] = next;
    mark(s, next, true);
    if (s->size == CELLS) {
        end_game(g, true);
    } else if (eats) {
        food(s, g);
    }
}

static void render(const void *state, const struct game *g, struct frame *f)
{
    const struct snake *s = state;
    gfx_score(f, g->score, "BEST", g->best);
    gfx_box(f, 1, 12, 126, 51);
    for (unsigned i = 0; i < s->size; ++i) {
        unsigned c = s->body[(s->head + CELLS - i) % CELLS];
        int x = 4 + c % COLS * 4, y = 14 + c / COLS * 4;
        gfx_fill(f, x, y, 4, 4, true);
        if (i == 0) {
            gfx_pixel(f, x + 1, y + 1, false);
            gfx_pixel(f, x + 2, y + 2, false);
        }
    }
    if (s->size != CELLS) {
        int x = 4 + s->food % COLS * 4, y = 14 + s->food / COLS * 4;
        gfx_fill(f, x, y + 1, 3, 1, true);
        gfx_fill(f, x + 1, y, 1, 3, true);
    }
}

const struct game_ops snake_game = {
    "CIRCUIT SNAKE", {"D-PAD TURNS", "EAT TO GROW", "AVOID WALLS AND TAIL"},
    sizeof(struct snake), init, input, update, render,
};
