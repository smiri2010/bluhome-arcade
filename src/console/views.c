#include "console.h"

static void text(struct frame *f, int x, int y, const char *label)
{
    gfx_text(f, x, y, label, 1, ALIGN_LEFT, true);
}

static void centered(struct frame *f, int x, int y, const char *label)
{
    gfx_text(f, x, y, label, 1, ALIGN_CENTER, true);
}

static void choice(struct frame *f, int x, int y, int w, const char *label, bool selected)
{
    if (selected) {
        gfx_fill(f, x, y-2, w, 9, true);
    }
    gfx_text(f, x+3, y, label, 1, ALIGN_LEFT, !selected);
}

static void boot(struct frame *f, const struct console *c)
{
    int age = clamp_int(c->age, 0, 72);
    int y = age < 18 ? 8 + (18 - age) / 2 : 7;
    gfx_sprite(f, SP_CABINET, 55, y, 2, true);
    if (age >= 12) {
        gfx_text(f, 64, 30, "BLUHOME", 2, ALIGN_CENTER, true);
    }
    if (age >= 21) {
        gfx_text(f, 64, 42, "ARCADE", 2, ALIGN_CENTER, true);
    }
    gfx_box(f, 33, 56, 62, 4);
    gfx_fill(f, 34, 57, age * 60 / 72, 2, true);
    if (age > 16 && age < 45) {
        gfx_pixel(f, 42, 14 + age % 6, true);
        gfx_pixel(f, 85, 12 + age % 9, true);
    }
}

static void score_at(struct frame *f, enum game_id id, uint32_t score, int x, int y,
                     unsigned scale, enum align align)
{
    if (id != MAZE || !score) {
        gfx_number(f, x, y, score, 3, scale, align);
        return;
    }
    uint32_t ms = 999999U - score % 1000000U;
    char time[8] = {
        '0' + (score / 1000000U) % 10U, '/', '0' + (ms / 10000U) % 10U,
        '0' + (ms / 1000U) % 10U, '.', '0' + (ms / 100U) % 10U, 0, 0,
    };
    if (ms >= 100000) {
        time[6] = time[5];
        time[5] = time[4];
        time[4] = time[3];
        time[3] = time[2];
        time[2] = '0' + ms / 100000U;
    }
    gfx_text(f, x, y, time, scale, align, true);
}

static void library(struct frame *f, const struct console *c)
{
    static const char *const tabs[] = {"GAMES", "RECORDS", "SETTINGS"};
    gfx_header(f, "BLUHOME ARCADE", tabs[c->tab]);
    if (c->tab) {
        gfx_sprite(f, c->tab == 1 ? SP_FLAG : SP_CABINET, 58, 17, 2, true);
        centered(f, 64, 43, c->tab == 1 ? "HIGH SCORES" : "CONSOLE OPTIONS");
        gfx_footer(f, "UP DOWN TAB", "ACTION OPEN");
        return;
    }
    int shift = c->age < 6 ? c->slide * (6 - (int)c->age) : 0;
    enum game_id prior = (c->selected + GAME_COUNT - 1) % GAME_COUNT;
    enum game_id next = (c->selected + 1) % GAME_COUNT;
    gfx_box(f, 14+shift, 17, 26, 20);
    gfx_box(f, 49+shift, 14, 30, 25);
    gfx_box(f, 88+shift, 17, 26, 20);
    gfx_fill(f, 52+shift, 17, 24, 19, true);
    gfx_icon(f, prior, 22+shift, 22, 1, true);
    gfx_icon(f, c->selected, 55+shift, 18, 2, false);
    gfx_icon(f, next, 96+shift, 22, 1, true);
    text(f, 3, 25, "<");
    text(f, 121, 25, ">");
    centered(f, 64, 42, games[c->selected]->title);
    text(f, 39, 48, "BEST");
    score_at(f, c->selected, c->profile.best[c->selected][c->profile.difficulty],
             59, 48, 1, ALIGN_LEFT);
    gfx_footer(f, "UP DOWN TAB", "ACTION PREVIEW");
}

static void preview(struct frame *f, const struct console *c)
{
    int cycle = c->age / 4 % 24;
    int step = cycle < 12 ? cycle : 24 - cycle;
    gfx_header(f, games[c->selected]->title, difficulty_names[c->profile.difficulty]);
    gfx_box(f, 31, 14, 66, 37);
    switch (c->selected) {
    case SNAKE:
        gfx_fill(f, 43, 37, 16+step, 3, true);
        gfx_fill(f, 56+step, 27, 3, 12, true);
        gfx_fill(f, 56+step, 27, 10, 3, true);
        gfx_fill(f, 85, 31, 2, 2, true);
        break;
    case ORBITAL:
        for (int i = 0; i < 4; ++i) {
            gfx_sprite(f, i % 2 ? SP_DRONE : SP_DRONE2, 36+step+i*12, 19, 1, true);
        }
        gfx_sprite(f, SP_SHIP, 54+step, 40, 1, true);
        gfx_fill(f, 58+step, 37-cycle%12, 1, 3, true);
        break;
    case STACK:
        gfx_box(f, 47, 17, 24, 31);
        for (int i = 0; i < 5; ++i) {
            gfx_box(f, 49+i*4, 42-(i%2)*3, 3, 3);
        }
        gfx_sprite(f, SP_BLOCK, 55, 20+step, 1, true);
        gfx_sprite(f, SP_BLOCK, 79, 22, 1, true);
        break;
    case REBOUND:
        for (int i = 0; i < 5; ++i) {
            gfx_box(f, 36+i*11, 20, 9, 4);
            if (i != 2) {
                gfx_fill(f, 36+i*11, 26, 9, 4, true);
            }
        }
        gfx_fill(f, 47+step, 45, 15, 2, true);
        gfx_fill(f, 48+cycle, 42-step, 2, 2, true);
        break;
    case WING:
        gfx_sprite(f, step % 2 ? SP_WING : SP_WING2, 44, 26+step/2, 1, true);
        gfx_box(f, 83-step, 15, 9, 15);
        gfx_box(f, 83-step, 42, 9, 8);
        break;
    case MAZE:
        gfx_box(f, 40, 19, 47, 25);
        gfx_fill(f, 51, 19, 2, 17, true);
        gfx_fill(f, 62, 27, 2, 17, true);
        gfx_fill(f, 73, 19, 2, 13, true);
        gfx_sprite(f, SP_FLAG, 79, 34, 1, true);
        gfx_fill(f, 43+step/3, 21+step, 3, 3, true);
        break;
    case ROAD:
        gfx_fill(f, 43, 15, 1, 35, true);
        gfx_fill(f, 84, 15, 1, 35, true);
        for (int y = 16 + cycle % 5; y < 47; y += 8) {
            gfx_fill(f, 64, y, 1, 3, true);
        }
        gfx_sprite(f, SP_CAR, 51+step, 40, 1, true);
        gfx_sprite(f, SP_CAR, 69, 17+step, 1, true);
        break;
    case RUNNER:
        gfx_fill(f, 32, 44, 64, 1, true);
        gfx_sprite(f, step % 2 ? SP_RUN : SP_RUN2, 42, 35-step/2, 1, true);
        gfx_sprite(f, SP_CONE, 82-cycle, 39, 1, true);
        gfx_sprite(f, SP_FLIER, 86-step, 22, 1, true);
        break;
    case RALLY:
        gfx_fill(f, 37, 24+step, 2, 8, true);
        gfx_fill(f, 89, 34-step, 2, 8, true);
        for (int y = 17; y < 46; y += 5) {
            gfx_fill(f, 64, y, 1, 2, true);
        }
        gfx_fill(f, 43 + cycle*2, 25+step, 2, 2, true);
        break;
    case ECHO: {
        static const enum sprite_id arrows[] = {SP_UP, SP_RIGHT, SP_DOWN, SP_LEFT};
        for (int i = 0; i < 4; ++i) {
            bool lit = (int)(c->age / 12 % 4) == i;
            int x = 38 + i * 14;
            gfx_box(f, x, 25, 10, 12);
            gfx_fill(f, x+1, 26, 8, 10, lit);
            gfx_sprite(f, arrows[i], x+1, 27, 1, !lit);
        }
        break;
    }
    }
    gfx_footer(f, "BACK", "ACTION CONTROLS");
}

static void instructions(struct frame *f, const struct console *c)
{
    const struct game_ops *game = games[c->selected];
    gfx_header(f, "HOW TO PLAY", game->title);
    gfx_icon(f, c->selected, 9, 22, 2, true);
    for (unsigned i = 0; i < ARRAY_LEN(game->instructions); ++i) {
        text(f, 32, 17+i*11, game->instructions[i]);
    }
    text(f, 32, 47, "BACK TO PAUSE");
    gfx_footer(f, "BACK", c->selected == MAZE && !c->profile.calibration.valid
                     ? "ACTION CALIBRATE" : "ACTION PLAY");
}

static void pause(struct frame *f, const struct console *c)
{
    static const char *const items[] = {"RESUME", "RESTART", "QUIT"};
    engine_render(&c->engine, f);
    gfx_fill(f, 32, 12, 64, 43, false);
    gfx_box(f, 32, 12, 64, 43);
    centered(f, 64, 17, "PAUSED");
    for (unsigned i = 0; i < ARRAY_LEN(items); ++i) {
        choice(f, 39, 27+i*10, 50, items[i], c->row == i);
    }
    gfx_fill(f, 0, 54, OLED_W, OLED_H - 54, false);
    gfx_footer(f, "BACK RESUME", "ACTION SELECT");
}

static void results(struct frame *f, const struct console *c)
{
    const struct game *g = &c->engine.run;
    if (c->age < 10) {
        engine_render(&c->engine, f);
        int height = c->age * 3;
        gfx_fill(f, 0, 0, 128, height, false);
        gfx_fill(f, 0, 64-height, 128, height, false);
        gfx_fill(f, 0, height, 128, 1, true);
        gfx_fill(f, 0, 63-height, 128, 1, true);
        return;
    }
    gfx_header(f, g->won ? "VICTORY" : "GAME OVER", games[c->selected]->title);
    centered(f, 64, 15, c->new_record ? "NEW BEST" : "FINAL SCORE");
    unsigned scale = c->selected == MAZE || g->score > 999999 ? 2 : 3;
    score_at(f, c->selected, g->score, 64, 24, scale, ALIGN_CENTER);
    centered(f, 64, 46, "UP RECORDS");
    if (c->new_record && c->age < 50) {
        for (unsigned i = 0; i < 7; ++i) {
            int travel = c->age / 3;
            gfx_pixel(f, 8 + 3*i + travel, 20 + (13*i+travel) % 22, true);
            gfx_pixel(f, 119 - 3*i - travel, 19 + (11*i+travel) % 22, true);
        }
    }
    gfx_footer(f, "BACK LIBRARY", "ACTION REPLAY");
}

static void records(struct frame *f, const struct console *c)
{
    gfx_header(f, "HIGH SCORES", difficulty_names[c->record_mode]);
    for (unsigned i = 0; i < 4; ++i) {
        enum game_id id = c->record_top + i;
        unsigned y = 14 + i * 10;
        text(f, 4, y, games[id]->title);
        score_at(f, id, c->profile.best[id][c->record_mode], 124, y, 1, ALIGN_RIGHT);
    }
    gfx_footer(f, "BACK", "LEFT RIGHT MODE");
}

static void settings(struct frame *f, const struct console *c)
{
    static const char *const labels[] = {"SOUND", "DIFFICULTY", "RACING TILT", "CALIBRATE MOTION"};
    const char *const values[] = {
        c->profile.sound ? "ON" : "OFF", difficulty_names[c->profile.difficulty],
        c->profile.racing_tilt ? "ON" : "OFF", c->profile.calibration.valid ? "OK" : "SET",
    };
    gfx_header(f, "SETTINGS", NULL);
    for (unsigned i = 0; i < ARRAY_LEN(labels); ++i) {
        bool focus = c->row == i;
        int y = 15+i*10;
        choice(f, 2, y, 124, labels[i], focus);
        gfx_text(f, 121, y, values[i], 1, ALIGN_RIGHT, !focus);
    }
    gfx_footer(f, "BACK", c->row == 3 ? "ACTION CALIBRATE" : "ACTION CHANGE");
}

static void calibration(struct frame *f, const struct console *c)
{
    const struct calibrator *cal = &c->calibrator;
    gfx_header(f, "MOTION CALIBRATION", c->saved_calibration ? "DONE" : NULL);
    if (c->saved_calibration) {
        gfx_sprite(f, SP_FLAG, 60, 17, 2, true);
        centered(f, 64, 39, "CALIBRATED");
        gfx_footer(f, "BACK", storage_pending() ? "SAVING" : "ACTION DONE");
        return;
    }
    static const char *const steps[] = {"HOLD CONSOLE LEVEL", "LOWER THE RIGHT EDGE", "LOWER THE BOTTOM EDGE"};
    centered(f, 64, 17, steps[cal->phase]);
    centered(f, 64, 28, !c->motion.raw.valid ? "WAITING FOR SENSOR" : cal->rejected ? "TRY AGAIN HOLD STILL"
             : cal->collecting ? "SAMPLING HOLD STILL" : "HOLD STILL");
    for (int i = 0; i < 3; ++i) {
        gfx_box(f, 28+i*25, 41, 22, 6);
        int fill = i < cal->phase ? 20 : i == cal->phase && cal->collecting ? cal->samples : 0;
        gfx_fill(f, 29+i*25, 42, fill, 4, true);
    }
    gfx_footer(f, "BACK", "ACTION SAMPLE");
}

void console_render(const struct console *c, struct frame *f)
{
    gfx_clear(f);
    switch (c->scene) {
    case BOOT: boot(f, c); break;
    case LIBRARY: library(f, c); break;
    case PREVIEW: preview(f, c); break;
    case INSTRUCTIONS: instructions(f, c); break;
    case PLAY: engine_render(&c->engine, f); break;
    case PAUSE: pause(f, c); break;
    case RESULTS: results(f, c); break;
    case RECORDS: records(f, c); break;
    case SETTINGS: settings(f, c); break;
    case CALIBRATION: calibration(f, c); break;
    }
    if (c->save_wait) {
        gfx_fill(f, 32, 24, 64, 16, false);
        gfx_box(f, 32, 24, 64, 16);
        centered(f, 64, 30, "SAVING");
    }
}
