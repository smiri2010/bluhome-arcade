#include "platform.h"

#include <zephyr/kernel.h>

struct pattern {
    uint16_t duration[7];
    uint16_t flash;
    uint8_t colors, priority;
};

static const struct pattern patterns[] = {
    [FX_BOOT]   = {{35,40,35,35,95},210,2,3},
    [FX_MOVE]   = {{18},0,0,0},
    [FX_SELECT] = {{30,36,52},100,2,1},
    [FX_SHOOT]  = {{24},0,0,0},
    [FX_JUMP]   = {{32},0,0,0},
    [FX_HIT]    = {{67},130,1,2},
    [FX_PICKUP] = {{25,25,33},85,2,1},
    [FX_CLEAR]  = {{42,35,42,35,85},220,2,3},
    [FX_OVER]   = {{95,45,85,45,140},360,1,4},
    [FX_RECORD] = {{35,32,55,32,55,32,120},370,3,5},
};
static const struct pattern *current;
static uint32_t deadline, led_deadline;
static uint8_t step;
static bool sound = true, led_active;

static void apply(void)
{
    handheld_outputs(sound && current && !(step & 1U),
                     current && led_active && (current->colors & 1),
                     current && led_active && (current->colors & 2));
}

void feedback(enum effect effect)
{
    const struct pattern *next = &patterns[effect];
    if (current && current->priority > next->priority) {
        return;
    }
    current = next;
    step = 0;
    uint32_t now = k_uptime_get_32();
    deadline = now + current->duration[0];
    led_deadline = now + current->flash;
    led_active = current->flash != 0;
    apply();
}

void fx_tick(uint32_t now)
{
    if (!current) {
        return;
    }
    bool change = false;
    if (led_active && (int32_t)(now - led_deadline) >= 0) {
        change = true;
        led_active = false;
    }
    if (step < ARRAY_LEN(current->duration) && (int32_t)(now - deadline) >= 0) {
        change = true;
        ++step;
        if (step < ARRAY_LEN(current->duration) && current->duration[step]) {
            deadline = now + current->duration[step];
        } else {
            step = ARRAY_LEN(current->duration);
        }
    }
    if (step == ARRAY_LEN(current->duration) && !led_active) {
        current = NULL;
    }
    if (change) {
        if (current && step == ARRAY_LEN(current->duration)) {
            handheld_outputs(false, current->colors & 1, current->colors & 2);
        } else {
            apply();
        }
    }
}

void fx_enable(bool enabled)
{
    sound = enabled;
    apply();
}

void fx_stop(void)
{
    current = NULL;
    led_active = false;
    apply();
}
