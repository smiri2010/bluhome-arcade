#include "console.h"

#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

const char *const difficulty_names[] = {"EASY", "NORMAL", "HARD"};

static void enter(struct console *c, enum scene next)
{
    c->scene = next;
    c->age = 0;
    c->row = 0;
    c->blocked = input_held();
    c->last_input = k_uptime_get_32();
    c->save_wait = false;
    bool motion_game = c->scene == PLAY && (c->selected == MAZE || c->selected == ROAD);
    bus_motion_enable(c->scene == CALIBRATION || (motion_game && c->profile.calibration.valid));
}

static uint32_t seed(struct console *c)
{
    c->randomizer = c->randomizer * 1664525U + 1013904223U;
    return c->randomizer ^ k_cycle_get_32();
}

static void game_environment(struct console *c, uint32_t now)
{
    struct game *g = &c->engine.run;
    g->held = input_held() & ~c->blocked;
    g->now_ms = now;
    g->motion_ok = c->motion.usable;
    g->tilt_x = c->motion.tilt_x;
    g->tilt_y = c->motion.tilt_y;
    g->shown_cue = c->displayed.ready ? c->displayed.cue : 0;
    g->shown_ms = c->displayed.cue_ms;
}

static void start_calibration(struct console *c, enum scene return_to)
{
    c->calibrator = (struct calibrator){0};
    c->saved_calibration = false;
    c->calibration_return = return_to;
    enter(c, CALIBRATION);
    feedback(FX_SELECT);
}

static void start_run(struct console *c)
{
    if (c->selected == MAZE && !c->profile.calibration.valid) {
        start_calibration(c, c->scene);
        return;
    }
    if (storage_busy()) {
        c->save_wait = true;
        return;
    }
    if (c->engine.ops) {
        engine_reset(&c->engine, seed(c));
    } else {
        engine_open(&c->engine, c->selected, c->profile.difficulty, seed(c), c->profile.racing_tilt);
    }
    c->engine.run.best = c->profile.best[c->selected][c->profile.difficulty];
    c->last_visible = k_uptime_get_32();
    c->new_record = false;
    enter(c, PLAY);
    feedback(FX_SELECT);
}

static void library(struct console *c)
{
    engine_close(&c->engine);
    c->tab = 0;
    enter(c, LIBRARY);
}

static void records(struct console *c, enum scene from)
{
    c->records_return = from;
    c->record_top = from == RESULTS ? clamp_int(c->selected, 0, GAME_COUNT - 4) : 0;
    c->record_mode = c->profile.difficulty;
    enter(c, RECORDS);
}

static void resume(struct console *c)
{
    if (storage_busy()) {
        c->row = 0;
        c->save_wait = true;
        return;
    }
    engine_pause(&c->engine, false);
    c->last_visible = k_uptime_get_32();
    enter(c, PLAY);
    feedback(FX_SELECT);
}

void console_init(struct console *c, uint32_t now)
{
    c->last_input = now;
    c->randomizer = now ^ k_cycle_get_32();
    int error = storage_load(&c->profile);
    if (error) {
        printk("Arcade profile load: %d\n", error);
    }
    fx_enable(c->profile.sound);
    enter(c, BOOT);
}

void console_sample(struct console *c, uint32_t now)
{
    display_info(&c->displayed);
    motion_update(&c->motion, &c->profile.calibration, now);
    if (c->scene == CALIBRATION && c->calibrator.collecting) {
        unsigned old_phase = c->calibrator.phase;
        if (calibration_update(&c->calibrator, &c->motion, &c->profile.calibration)) {
            c->saved_calibration = true;
            storage_changed();
            feedback(FX_CLEAR);
        } else if (c->calibrator.rejected) {
            feedback(FX_HIT);
        } else if (old_phase != c->calibrator.phase) {
            feedback(FX_PICKUP);
        }
    }
    if (c->scene == PLAY) {
        game_environment(c, now);
        if (c->displayed.ready) {
            c->last_visible = now;
        }
    }
}

static void navigate_library(struct console *c, enum key key, bool pressed)
{
    if (key == LEFT || key == RIGHT) {
        int delta = key == RIGHT ? 1 : -1;
        c->selected = (c->selected + GAME_COUNT + delta) % GAME_COUNT;
        c->tab = 0;
        c->slide = delta;
        c->age = 0;
        feedback(FX_MOVE);
    } else if (key == UP || key == DOWN) {
        c->tab = (c->tab + (key == DOWN ? 1 : 2)) % 3;
        feedback(FX_MOVE);
    } else if (key == A && pressed) {
        if (c->tab == 1) {
            records(c, LIBRARY);
        } else {
            enter(c, c->tab == 2 ? SETTINGS : PREVIEW);
        }
        feedback(FX_SELECT);
    } else if (key == B && pressed) {
        c->tab = 0;
    }
}

static void settings_key(struct console *c, enum key key, bool pressed)
{
    if (key == B && pressed) {
        enter(c, LIBRARY);
    } else if (key == UP || key == DOWN) {
        c->row = (c->row + (key == DOWN ? 1 : 3)) % 4;
        feedback(FX_MOVE);
    } else if (pressed && (key == A || key == LEFT || key == RIGHT)) {
        if (c->row == 3) {
            if (key == A) {
                start_calibration(c, SETTINGS);
            }
            return;
        }
        if (c->row == 0) {
            c->profile.sound = !c->profile.sound;
            fx_enable(c->profile.sound);
        } else if (c->row == 1) {
            c->profile.difficulty = (c->profile.difficulty + (key == LEFT ? 2 : 1)) % DIFFICULTY_COUNT;
        } else {
            c->profile.racing_tilt = !c->profile.racing_tilt;
        }
        storage_changed();
        feedback(FX_SELECT);
    }
}

void console_key(struct console *c, const struct key_event *e)
{
    uint32_t mask = KEY_MASK(e->key);
    if (e->action == RELEASE) {
        c->blocked &= ~mask;
        return;
    }
    if (c->blocked & mask) {
        return;
    }
    c->last_input = e->at_ms;
    bool pressed = e->action == PRESS;
    if (pressed) {
        c->last_edge = e->at_ms;
    }
    if (c->sleep) {
        c->sleep = 0;
        display_power(0);
        c->blocked = input_held();
        return;
    }
    if (c->scene == PLAY) {
        if (pressed && e->key == B) {
            engine_pause(&c->engine, true);
            enter(c, PAUSE);
            feedback(FX_SELECT);
        } else {
            game_environment(c, e->at_ms);
            engine_input(&c->engine, e);
        }
        return;
    }
    if (e->action != PRESS && e->action != REPEAT) {
        return;
    }
    if (c->save_wait) {
        if (pressed && e->key == B) {
            c->save_wait = false;
        }
        return;
    }
    switch (c->scene) {
    case BOOT:
        if (pressed && e->key == A && c->boot_chimed) {
            library(c);
        }
        break;
    case LIBRARY:
        navigate_library(c, e->key, pressed);
        break;
    case PREVIEW:
        if (pressed && e->key == A) {
            enter(c, INSTRUCTIONS);
            feedback(FX_SELECT);
        } else if (pressed && e->key == B) {
            enter(c, LIBRARY);
        }
        break;
    case INSTRUCTIONS:
        if (pressed && e->key == A) {
            start_run(c);
        } else if (pressed && e->key == B) {
            enter(c, PREVIEW);
        }
        break;
    case PAUSE:
        if (e->key == UP || e->key == DOWN) {
            c->row = (c->row + (e->key == DOWN ? 1 : 2)) % 3;
            feedback(FX_MOVE);
        } else if (pressed && (e->key == A || e->key == B)) {
            if (e->key == B || c->row == 0) {
                resume(c);
            } else if (c->row == 1) {
                start_run(c);
            } else {
                library(c);
            }
        }
        break;
    case RESULTS:
        if (pressed && e->key == A) {
            start_run(c);
        } else if (pressed && e->key == UP) {
            records(c, RESULTS);
        } else if (pressed && e->key == B) {
            library(c);
        }
        break;
    case RECORDS:
        if (e->key == UP || e->key == DOWN) {
            c->record_top = clamp_int(c->record_top + (e->key == DOWN ? 1 : -1), 0, GAME_COUNT - 4);
            feedback(FX_MOVE);
        } else if (e->key == LEFT || e->key == RIGHT) {
            c->record_mode = (c->record_mode + (e->key == RIGHT ? 1 : 2)) % DIFFICULTY_COUNT;
            feedback(FX_MOVE);
        } else if (pressed && e->key == B) {
            enter(c, c->records_return);
        }
        break;
    case SETTINGS:
        settings_key(c, e->key, pressed);
        break;
    case CALIBRATION:
        if (pressed && (e->key == B || (e->key == A && c->saved_calibration))) {
            enter(c, c->calibration_return);
        } else if (pressed && e->key == A && !c->calibrator.collecting) {
            if (c->motion.raw.valid) {
                c->calibration_begin = e->at_ms;
                calibration_start(&c->calibrator);
            } else {
                feedback(FX_HIT);
            }
        }
        break;
    case PLAY:
        break;
    }
}

static void wrap_up(struct console *c)
{
    uint32_t *best = &c->profile.best[c->selected][c->profile.difficulty];
    c->new_record = c->engine.run.score > *best;
    if (c->new_record) {
        *best = c->engine.run.score;
        storage_changed();
    }
    enter(c, RESULTS);
    storage_service(&c->profile, k_uptime_get_32());
    feedback(c->new_record ? FX_RECORD : c->engine.run.won ? FX_CLEAR : FX_OVER);
}

void console_update(struct console *c, uint32_t now)
{
    ++c->age;
    if (c->save_wait && !storage_busy()) {
        c->save_wait = false;
        if (c->scene == PAUSE && c->row == 0) {
            resume(c);
        } else {
            start_run(c);
        }
    }
    if (c->scene == BOOT && c->displayed.ready) {
        if (!c->boot_chimed) {
            c->age = 0;
            c->boot_chimed = true;
            feedback(FX_BOOT);
        } else if (c->age >= 72) {
            library(c);
        }
    }
    if (c->scene == PLAY) {
        if (now - c->last_visible > 1200) {
            engine_pause(&c->engine, true);
            enter(c, PAUSE);
        } else {
            game_environment(c, now);
            engine_update(&c->engine);
            if (c->engine.run.ended) {
                wrap_up(c);
            }
        }
    } else if (c->scene != BOOT) {
        if (c->scene == CALIBRATION && c->calibrator.collecting && now - c->calibration_begin > 1600) {
            c->calibrator.collecting = false;
            c->calibrator.rejected = true;
        }
        if (c->scene != SETTINGS && (c->scene != CALIBRATION || c->saved_calibration)) {
            storage_service(&c->profile, now);
        }
        if (c->scene != CALIBRATION) {
            uint32_t idle = now - c->last_input;
            uint8_t next = idle > 90000 ? 2 : idle > 45000 ? 1 : 0;
            if (next != c->sleep) {
                c->sleep = next;
                display_power(next);
                if (next == 2) {
                    fx_stop();
                }
            }
        }
    }
}
