#ifndef ARCADE_H
#define ARCADE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define STEP_MS 20
#define GAME_COUNT 10
#define GAME_STATE_BYTES 3072
#define KEY_MASK(key) (1U << (key))
#define ARRAY_LEN(array) (sizeof(array) / sizeof((array)[0]))

enum key { UP, DOWN, LEFT, RIGHT, A, B, KEY_COUNT };
enum key_action { PRESS, RELEASE, HOLD, REPEAT };
enum difficulty { EASY, NORMAL, HARD, DIFFICULTY_COUNT };
enum effect {
    FX_BOOT, FX_MOVE, FX_SELECT, FX_SHOOT, FX_JUMP, FX_HIT,
    FX_PICKUP, FX_CLEAR, FX_OVER, FX_RECORD, FX_COUNT
};

struct key_event {
    enum key key;
    enum key_action action;
    uint32_t at_ms;
};

struct frame;
struct game {
    uint32_t rng;
    uint32_t score;
    uint32_t best;
    uint32_t cue;
    uint32_t shown_cue;
    uint32_t shown_ms;
    uint32_t now_ms;
    uint32_t held;
    int16_t tilt_x, tilt_y;
    enum difficulty difficulty;
    bool motion_ok, tilt_default;
    bool ended, won;
};

struct game_ops {
    const char *title;
    const char *instructions[3];
    size_t bytes;
    void (*init)(void *, struct game *);
    void (*input)(void *, struct game *, const struct key_event *);
    void (*update)(void *, struct game *);
    void (*render)(const void *, const struct game *, struct frame *);
};

enum game_id { SNAKE, ORBITAL, STACK, REBOUND, WING, MAZE, ROAD, RUNNER, RALLY, ECHO };
extern const struct game_ops *const games[GAME_COUNT];

struct engine {
    struct game run;
    const struct game_ops *ops;
    bool paused;
    _Alignas(max_align_t) unsigned char state[GAME_STATE_BYTES];
};

void engine_open(struct engine *, enum game_id, enum difficulty, uint32_t seed, bool tilt);
void engine_reset(struct engine *, uint32_t seed);
void engine_input(struct engine *, const struct key_event *);
void engine_update(struct engine *);
void engine_render(const struct engine *, struct frame *);
void engine_pause(struct engine *, bool paused);
void engine_close(struct engine *);

struct bounds { int x, y, w, h; };
bool overlap(struct bounds a, struct bounds b);
unsigned random_below(struct game *, unsigned bound);
unsigned tick_period(enum difficulty, unsigned easy, unsigned normal, unsigned hard);
int clamp_int(int value, int low, int high);
void end_game(struct game *, bool won);
void feedback(enum effect);

#endif
