#include "arcade.h"

#include <string.h>

extern const struct game_ops snake_game, orbital_game, stack_game, rebound_game, wing_game;
extern const struct game_ops maze_game, road_game, runner_game, rally_game, echo_game;

const struct game_ops *const games[GAME_COUNT] = {
    [SNAKE] = &snake_game, [ORBITAL] = &orbital_game, [STACK] = &stack_game,
    [REBOUND] = &rebound_game, [WING] = &wing_game, [MAZE] = &maze_game,
    [ROAD] = &road_game, [RUNNER] = &runner_game, [RALLY] = &rally_game,
    [ECHO] = &echo_game,
};

void engine_open(struct engine *engine, enum game_id id, enum difficulty difficulty,
                 uint32_t seed, bool tilt)
{
    engine->ops = games[id];
    engine->run = (struct game){ .difficulty = difficulty, .tilt_default = tilt };
    engine_reset(engine, seed);
}

void engine_reset(struct engine *engine, uint32_t seed)
{
    enum difficulty difficulty = engine->run.difficulty;
    bool tilt = engine->run.tilt_default;
    engine->paused = false;
    engine->run = (struct game){
        .difficulty = difficulty, .tilt_default = tilt, .rng = seed ? seed : 1,
    };
    memset(engine->state, 0, engine->ops->bytes);
    engine->ops->init(engine->state, &engine->run);
}

void engine_input(struct engine *engine, const struct key_event *event)
{
    if (!engine->paused && !engine->run.ended) {
        engine->ops->input(engine->state, &engine->run, event);
    }
}

void engine_update(struct engine *engine)
{
    if (!engine->paused && !engine->run.ended) {
        engine->ops->update(engine->state, &engine->run);
    }
}

void engine_render(const struct engine *engine, struct frame *frame)
{
    engine->ops->render(engine->state, &engine->run, frame);
}

void engine_pause(struct engine *engine, bool paused)
{
    engine->paused = paused;
}

void engine_close(struct engine *engine)
{
    engine->ops = NULL;
}

bool overlap(struct bounds a, struct bounds b)
{
    return a.x < b.x + b.w && b.x < a.x + a.w &&
           a.y < b.y + b.h && b.y < a.y + a.h;
}

unsigned random_below(struct game *game, unsigned bound)
{
    uint32_t x = game->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    game->rng = x;
    return (unsigned)(((uint64_t)x * bound) >> 32);
}

unsigned tick_period(enum difficulty level, unsigned easy, unsigned normal, unsigned hard)
{
    const unsigned periods[] = { easy, normal, hard };
    return periods[level];
}

int clamp_int(int value, int low, int high)
{
    if (value < low) {
        return low;
    }
    return value > high ? high : value;
}

void end_game(struct game *game, bool won)
{
    game->ended = true;
    game->won = won;
}
