#include "gfx.h"

#include <stdlib.h>

#define Q 256
#define TILE 6
#define X0 7
#define Y0 10
#define COLS 19
#define ROWS 9

static const char layouts[][ROWS][COLS + 1] = {
    {
        "###################",
        "#S#......T#...#...#",
        "#.###.#.###.#.#.#.#",
        "#...#.#.....#...#.#",
        "###.#####.#######.#",
        "#T#.#...#T#.....#.#",
        "#.#.#.#.###.###.#.#",
        "#.....#.....#T...F#",
        "###################",
    }, {
        "###################",
        "#S#T#...#.....#..T#",
        "#.#.#.#.#.#.#.#.###",
        "#.#.#.#...#.#.#...#",
        "#.#.#.#####.#.###.#",
        "#.#...#.....#...#.#",
        "#.#####.#######.#.#",
        "#.......#T.......F#",
        "###################",
    }, {
        "###################",
        "#S#.......#T......#",
        "#.#.#####.#######.#",
        "#...#.....#.......#",
        "#####.#####.#####.#",
        "#..T#...#T..#.....#",
        "#.#####.###.#.#####",
        "#...........#....F#",
        "###################",
    }, {
        "###################",
        "#S......#........T#",
        "#######.#.#####.###",
        "#.......#T#...#...#",
        "#.#########.#.###.#",
        "#.#T........#.#...#",
        "#.###.#######.#.#.#",
        "#.....#T........#F#",
        "###################",
    },
};

struct maze {
    int32_t x, y, vx, vy;
    uint16_t ticks, total;
    uint8_t level, recovering;
};
_Static_assert(sizeof(struct maze) <= GAME_STATE_BYTES, "Tilt Maze state");

static void home(struct maze *s)
{
    s->x = (X0 + TILE + TILE / 2) * Q;
    s->y = (Y0 + TILE + TILE / 2) * Q;
    s->vx = s->vy = 0;
}

static void init(void *state, struct game *g)
{
    (void)g;
    home(state);
}

static void input(void *state, struct game *g, const struct key_event *e)
{
    (void)state;
    (void)g;
    (void)e;
}

static char at(const struct maze *s, int x, int y)
{
    if (x < X0 || y < Y0 || x >= X0 + COLS * TILE || y >= Y0 + ROWS * TILE) {
        return '#';
    }
    return layouts[s->level][(y - Y0) / TILE][(x - X0) / TILE];
}

static bool fits(const struct maze *s, int x, int y)
{
    x /= Q;
    y /= Q;
    return at(s, x - 1, y - 1) != '#' && at(s, x + 1, y - 1) != '#' &&
           at(s, x - 1, y + 1) != '#' && at(s, x + 1, y + 1) != '#';
}

static void update(void *state, struct game *g)
{
    struct maze *s = state;
    if (!g->motion_ok) {
        s->vx = s->vy = 0;
        return;
    }
    unsigned timeout = 50 * tick_period(g->difficulty, 75, 60, 48);
    if (++s->ticks >= timeout) {
        end_game(g, false);
        return;
    }
    if (s->recovering) {
        --s->recovering;
        return;
    }
    bool brake = g->held & KEY_MASK(A);
    int want_x = g->tilt_x * (brake ? 1 : 4);
    int want_y = g->tilt_y * (brake ? 1 : 4);
    s->vx += (want_x - s->vx) / 4;
    s->vy += (want_y - s->vy) / 4;
    if (!want_x && abs(s->vx) < 4) {
        s->vx = 0;
    }
    if (!want_y && abs(s->vy) < 4) {
        s->vy = 0;
    }
    for (unsigned i = 0; i < 2; ++i) {
        if (fits(s, s->x + s->vx / 2, s->y)) {
            s->x += s->vx / 2;
        } else {
            s->vx = 0;
        }
        if (fits(s, s->x, s->y + s->vy / 2)) {
            s->y += s->vy / 2;
        } else {
            s->vy = 0;
        }
    }
    switch (at(s, s->x / Q, s->y / Q)) {
    case 'T':
        s->ticks += 150;
        s->recovering = 22;
        home(s);
        feedback(FX_HIT);
        break;
    case 'F':
        s->total += s->ticks;
        g->score = (s->level + 1U) * 1000000U + 999999U - s->total * STEP_MS;
        if (s->level + 1U == ARRAY_LEN(layouts)) {
            end_game(g, true);
        } else {
            ++s->level;
            s->ticks = 0;
            s->recovering = 20;
            home(s);
            feedback(FX_CLEAR);
        }
        break;
    default:
        break;
    }
}

static void render(const void *state, const struct game *g, struct frame *f)
{
    const struct maze *s = state;
    gfx_header(f, "MAZE", NULL);
    gfx_number(f, 24, 2, s->level + 1U, 2, 1, ALIGN_LEFT);
    uint32_t seconds = s->ticks / 50;
    gfx_number(f, 106, 2, seconds / 60, 2, 1, ALIGN_RIGHT);
    gfx_text(f, 108, 2, ":", 1, ALIGN_LEFT, true);
    gfx_number(f, 124, 2, seconds % 60, 2, 1, ALIGN_RIGHT);
    for (int y = 0; y < ROWS; ++y) {
        for (int x = 0; x < COLS; ++x) {
            int ox = X0 + x * TILE, oy = Y0 + y * TILE;
            char tile = layouts[s->level][y][x];
            if (tile == '#') {
                gfx_fill(f, ox, oy, TILE, TILE, true);
                gfx_pixel(f, ox + 2, oy + 2, false);
                gfx_pixel(f, ox + 4, oy + 4, false);
            } else if (tile == 'T') {
                gfx_line(f, ox + 1, oy + 1, ox + 4, oy + 4, true);
                gfx_line(f, ox + 4, oy + 1, ox + 1, oy + 4, true);
            } else if (tile == 'F') {
                gfx_sprite(f, SP_FLAG, ox, oy, 1, true);
            }
        }
    }
    int x = s->x / Q, y = s->y / Q;
    gfx_fill(f, x - 1, y - 1, 3, 3, true);
    if (!g->motion_ok || s->recovering) {
        gfx_fill(f, 26, 29, 76, 13, false);
        gfx_box(f, 26, 29, 76, 13);
        gfx_text(f, 64, 33, g->motion_ok ? "CHECKPOINT" : "WAITING FOR TILT",
                 1, ALIGN_CENTER, true);
    }
}

const struct game_ops maze_game = {
    "TILT MAZE", {"TILT TO ROLL", "HOLD ACTION TO BRAKE", "AVOID TRAPS REACH FLAG"},
    sizeof(struct maze), init, input, update, render,
};
