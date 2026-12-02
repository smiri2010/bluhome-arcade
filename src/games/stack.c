#include "gfx.h"

#include <string.h>

#define COLS 10
#define ROWS 16

struct stack {
    uint16_t board[ROWS], lines;
    int8_t x, y;
    uint8_t shape, next, rotation, bag[7], bag_pos;
    uint8_t fall, grounded, kicks, flash;
};
_Static_assert(sizeof(struct stack) <= GAME_STATE_BYTES, "Stack state");

static const uint8_t shapes[][4] = {
    {0,15,0,0}, {3,3,0,0}, {2,7,0,0}, {6,3,0,0},
    {3,6,0,0}, {1,7,0,0}, {4,7,0,0},
};

static bool tile(unsigned shape, unsigned r, int x, int y)
{
    int width = shape == 0 ? 4 : shape == 1 ? 2 : 3;
    if (x >= width || y >= width) {
        return false;
    }
    for (unsigned n = 0; n < r; ++n) {
        int next_x = y;
        y = width - 1 - x;
        x = next_x;
    }
    return shapes[shape][y] & (1U << x);
}

static bool fits(const struct stack *s, int x, int y, unsigned rotation)
{
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            if (tile(s->shape, rotation, col, row)) {
                int board_x = x + col, board_y = y + row;
                if ((unsigned)board_x >= COLS || board_y >= ROWS ||
                    (board_y >= 0 && (s->board[board_y] & (1U << board_x)))) {
                    return false;
                }
            }
        }
    }
    return true;
}

static uint8_t draw_piece(struct stack *s, struct game *g)
{
    if (s->bag_pos == ARRAY_LEN(s->bag)) {
        for (unsigned i = 0; i < ARRAY_LEN(s->bag); ++i) {
            s->bag[i] = i;
        }
        for (unsigned i = ARRAY_LEN(s->bag) - 1; i > 0; --i) {
            unsigned j = random_below(g, i + 1);
            uint8_t temp = s->bag[i];
            s->bag[i] = s->bag[j];
            s->bag[j] = temp;
        }
        s->bag_pos = 0;
    }
    return s->bag[s->bag_pos++];
}

static void spawn(struct stack *s, struct game *g)
{
    s->shape = s->next;
    s->next = draw_piece(s, g);
    s->x = 3;
    s->y = 0;
    s->rotation = s->fall = s->grounded = s->kicks = 0;
    if (!fits(s, s->x, s->y, s->rotation)) {
        end_game(g, false);
    }
}

static void init(void *state, struct game *g)
{
    struct stack *s = state;
    s->bag_pos = ARRAY_LEN(s->bag);
    s->next = draw_piece(s, g);
    spawn(s, g);
}

static void input(void *state, struct game *g, const struct key_event *e)
{
    (void)g;
    struct stack *s = state;
    if (e->action != PRESS && e->action != REPEAT) {
        return;
    }
    int dx = (e->key == RIGHT) - (e->key == LEFT);
    if (dx && fits(s, s->x + dx, s->y, s->rotation)) {
        s->x += dx;
    } else if ((e->key == A || e->key == UP) && e->action == PRESS) {
        static const int8_t offsets[][2] = {{0,0},{-1,0},{1,0},{-2,0},{2,0},{0,-1}};
        unsigned r = (s->rotation + 1) % 4;
        for (unsigned i = 0; i < ARRAY_LEN(offsets); ++i) {
            int x = s->x + offsets[i][0], y = s->y + offsets[i][1];
            if (fits(s, x, y, r)) {
                s->x = x;
                s->y = y;
                s->rotation = r;
                if (s->grounded && s->kicks < 8) {
                    s->grounded = 0;
                    ++s->kicks;
                }
                break;
            }
        }
    }
}

static void lock_piece(struct stack *s, struct game *g)
{
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
            if (tile(s->shape, s->rotation, x, y)) {
                if (s->y + y < 0) {
                    end_game(g, false);
                    return;
                }
                s->board[s->y + y] |= 1U << (s->x + x);
            }
        }
    }
    int dest = ROWS - 1;
    for (int row = ROWS - 1; row >= 0; --row) {
        if (s->board[row] != (1U << COLS) - 1) {
            s->board[dest--] = s->board[row];
        }
    }
    unsigned cleared = dest + 1;
    memset(s->board, 0, cleared * sizeof(s->board[0]));
    if (cleared) {
        static const uint16_t points[] = { 0, 100, 260, 480, 800 };
        g->score += points[cleared] * (1 + s->lines / 5);
        s->lines += cleared;
        s->flash = 7;
        feedback(FX_PICKUP);
    }
    spawn(s, g);
}

static void update(void *state, struct game *g)
{
    struct stack *s = state;
    if (s->flash) {
        --s->flash;
    }
    bool soft = g->held & KEY_MASK(DOWN);
    int normal = tick_period(g->difficulty, 43, 35, 27);
    unsigned period = soft ? 2 : clamp_int(normal - (s->lines / 5) * 3, 3, normal);
    if (fits(s, s->x, s->y + 1, s->rotation)) {
        s->grounded = 0;
        if (++s->fall >= period) {
            s->fall = 0;
            ++s->y;
            g->score += soft;
        }
    } else if (++s->grounded >= (soft ? 4 : 17)) {
        lock_piece(s, g);
    }
}

static void render(const void *state, const struct game *g, struct frame *f)
{
    const struct stack *s = state;
    gfx_header(f, "STACK SHIFT", NULL);
    gfx_text(f, 103, 2, "LV", 1, ALIGN_LEFT, true);
    gfx_number(f, 125, 2, 1 + s->lines / 5, 2, 1, ALIGN_RIGHT);
    gfx_box(f, 5, 11, 34, 52);
    for (int row = 0; row < ROWS; ++row) {
        for (int col = 0; col < COLS; ++col) {
            if (s->board[row] & (1U << col)) {
                gfx_fill(f, 7 + 3*col, 13 + 3*row, 2, 2, true);
            }
        }
    }
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            if (s->y + row >= 0 && tile(s->shape, s->rotation, col, row)) {
                gfx_fill(f, 7 + 3*(s->x + col), 13 + 3*(s->y + row), 2, 2, true);
            }
            if (tile(s->next, 0, col, row)) {
                gfx_fill(f, 53 + 4*col, 23 + 4*row, 3, 3, true);
            }
        }
    }
    gfx_text(f, 50, 14, "NEXT", 1, ALIGN_LEFT, true);
    gfx_box(f, 50, 21, 22, 17);
    gfx_text(f, 81, 14, "SCORE", 1, ALIGN_LEFT, true);
    gfx_number(f, 125, 24, g->score, 3, g->score < 1000000 ? 2 : 1, ALIGN_RIGHT);
    gfx_fill(f, 50, 42, 73, s->flash ? 2 : 1, true);
    gfx_text(f, 50, 49, "LINES", 1, ALIGN_LEFT, true);
    gfx_number(f, 125, 49, s->lines, 2, 1, ALIGN_RIGHT);
    gfx_text(f, 125, 57, "ACTION ROTATE", 1, ALIGN_RIGHT, true);
}

const struct game_ops stack_game = {
    "STACK SHIFT", {"LEFT RIGHT MOVE", "DOWN SOFT DROP", "UP OR ACTION TO ROTATE"},
    sizeof(struct stack), init, input, update, render,
};
