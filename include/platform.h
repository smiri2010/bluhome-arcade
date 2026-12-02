#ifndef ARCADE_PLATFORM_H
#define ARCADE_PLATFORM_H

#include "arcade.h"
#include "gfx.h"

struct calibration {
    int16_t zero[3];
    uint8_t axis_x, axis_y;
    int8_t sign_x, sign_y;
    uint8_t valid;
};

struct profile {
    uint32_t best[GAME_COUNT][DIFFICULTY_COUNT];
    struct calibration calibration;
    uint8_t sound, difficulty, racing_tilt;
};

struct motion_sample {
    int16_t axis[3];
    uint32_t seq, at_ms;
    bool valid;
};

struct motion {
    struct motion_sample raw;
    int32_t filtered[3];
    int16_t tilt_x, tilt_y;
    bool fresh, usable;
};

struct calibrator {
    int16_t points[3][3];
    int32_t sum[3];
    int16_t low[3], high[3];
    uint8_t phase, samples;
    bool collecting, rejected;
};

struct display_info {
    uint32_t frames, bytes, spans, errors, at_ms, cue, cue_ms, source_ms;
    bool ready;
};

int handheld_gpio_init(void);
int handheld_inputs_init(void);
int handheld_read(enum key);
void handheld_outputs(bool buzzer, bool red, bool blue);

void input_poll(uint32_t now);
bool input_next(struct key_event *);
uint32_t input_held(void);
unsigned input_drops(void);

void fx_enable(bool enabled);
void fx_tick(uint32_t now);
void fx_stop(void);

void bus_start(void);
struct frame *display_acquire(void);
void display_submit(struct frame *, uint32_t cue, uint32_t source_ms);
void display_info(struct display_info *);
void display_power(uint8_t mode);
void bus_motion_enable(bool enabled);
void bus_motion_read(struct motion_sample *);

void motion_update(struct motion *, const struct calibration *, uint32_t now);
void calibration_start(struct calibrator *);
bool calibration_update(struct calibrator *, const struct motion *, struct calibration *);

int storage_load(struct profile *);
void storage_changed(void);
void storage_service(const struct profile *, uint32_t now);
bool storage_pending(void);
bool storage_busy(void);

#endif
