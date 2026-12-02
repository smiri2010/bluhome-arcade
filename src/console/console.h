#ifndef ARCADE_CONSOLE_H
#define ARCADE_CONSOLE_H

#include "platform.h"

enum scene { BOOT, LIBRARY, PREVIEW, INSTRUCTIONS, PLAY, PAUSE, RESULTS, RECORDS, SETTINGS, CALIBRATION };

struct console {
    struct engine engine;
    struct profile profile;
    struct motion motion;
    struct calibrator calibrator;
    struct display_info displayed;
    enum scene scene, calibration_return, records_return;
    enum game_id selected;
    uint32_t age, blocked, last_input, last_edge, last_visible, randomizer;
    uint32_t calibration_begin;
    uint8_t tab, row, record_top, record_mode, sleep;
    int8_t slide;
    bool new_record, save_wait, saved_calibration, boot_chimed;
};

extern const char *const difficulty_names[DIFFICULTY_COUNT];

void console_init(struct console *, uint32_t now);
void console_sample(struct console *, uint32_t now);
void console_key(struct console *, const struct key_event *);
void console_update(struct console *, uint32_t now);
void console_render(const struct console *, struct frame *);

#endif
