#include "gfx.h"

enum echo_phase { SHOW, BLANK, REPEAT_PATTERN, CORRECT };
struct echo {
    enum key pattern[32];
    enum echo_phase phase;
    uint8_t length, index;
    uint16_t age;
};
_Static_assert(sizeof(struct echo) <= GAME_STATE_BYTES, "Echo state");

static void phase(struct echo *s, struct game *g, enum echo_phase next)
{
    s->phase = next;
    s->age = 0;
    if (++g->cue == 0) {
        ++g->cue;
    }
}

static void extend(struct echo *s, struct game *g)
{
    s->pattern[s->length++] = random_below(g, 4);
    s->index = 0;
    phase(s, g, SHOW);
}

static void init(void *state, struct game *g)
{
    struct echo *s = state;
    g->cue = g->rng;
    s->pattern[s->length++] = random_below(g, 4);
    extend(s, g);
}

static void input(void *state, struct game *g, const struct key_event *e)
{
    struct echo *s = state;
    if (e->action != PRESS || e->key > RIGHT || s->phase != REPEAT_PATTERN ||
        g->cue != g->shown_cue || (int32_t)(e->at_ms - g->shown_ms) < 0) {
        return;
    }
    if (e->key != s->pattern[s->index]) {
        end_game(g, false);
        return;
    }
    unsigned time = s->age * STEP_MS;
    g->score += 100 + (time < 1200 ? (1200 - time) / 20 : 0);
    feedback(FX_PICKUP);
    ++s->index;
    if (s->index == s->length) {
        phase(s, g, CORRECT);
        feedback(FX_CLEAR);
    } else {
        phase(s, g, REPEAT_PATTERN);
    }
}

static void update(void *state, struct game *g)
{
    struct echo *s = state;
    if (g->cue != g->shown_cue) {
        return;
    }
    ++s->age;
    switch (s->phase) {
    case SHOW:
        if (s->age >= (unsigned)clamp_int((int)tick_period(g->difficulty, 39, 32, 26) -
                                          s->length / 4, 16, 39)) {
            phase(s, g, BLANK);
        }
        break;
    case BLANK:
        if (s->age >= 8) {
            if (++s->index == s->length) {
                s->index = 0;
                phase(s, g, REPEAT_PATTERN);
            } else {
                phase(s, g, SHOW);
            }
        }
        break;
    case REPEAT_PATTERN:
        if (s->age >= tick_period(g->difficulty, 240, 175, 130)) {
            end_game(g, false);
        }
        break;
    case CORRECT:
        if (s->age >= 31) {
            if (s->length == ARRAY_LEN(s->pattern)) {
                end_game(g, true);
            } else {
                extend(s, g);
            }
        }
        break;
    }
}

static void render(const void *state, const struct game *g, struct frame *f)
{
    const struct echo *s = state;
    static const enum sprite_id arrows[] = {SP_UP, SP_DOWN, SP_LEFT, SP_RIGHT};
    static const uint8_t x[] = {55,55,34,76}, y[] = {20,43,36,36};
    gfx_score(f, g->score, "ROUND", s->length - 1U);
    const char *label = s->phase == REPEAT_PATTERN ? "YOUR TURN"
                      : s->phase == CORRECT ? "GOOD" : "WATCH";
    gfx_text(f, 64, 13, label, 1, ALIGN_CENTER, true);
    for (unsigned key = UP; key <= RIGHT; ++key) {
        bool lit = s->phase == SHOW && s->pattern[s->index] == key;
        gfx_box(f, x[key], y[key], 18, 16);
        if (lit) {
            gfx_fill(f, x[key]+2, y[key]+2, 14, 12, true);
        }
        gfx_sprite(f, arrows[key], x[key]+5, y[key]+4, 1, !lit);
    }
    gfx_number(f, 124, 26, s->phase == REPEAT_PATTERN ? s->index : s->phase == CORRECT
               ? s->length : s->index + 1U, 2, 1, ALIGN_RIGHT);
    gfx_fill(f, 108, 34, 16, 1, true);
    gfx_number(f, 124, 37, s->length, 2, 1, ALIGN_RIGHT);
}

const struct game_ops echo_game = {
    "ARROW ECHO", {"WATCH THE ARROWS", "USE D-PAD TO REPEAT", "FAST ANSWERS SCORE MORE"},
    sizeof(struct echo), init, input, update, render,
};
