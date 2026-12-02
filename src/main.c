#include "console/console.h"

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/debug/thread_analyzer.h>

static struct console arcade;

#if defined(CONFIG_ARCADE_DIAGNOSTICS)
static uint32_t measured_frames, measured_bytes, measured_spans, dropped_ticks;
static uint32_t update_us, render_us, max_latency, measured_edge, next_report = 20000;

static void report(uint32_t now)
{
    const struct display_info *d = &arcade.displayed;
    if (d->source_ms && d->source_ms != measured_edge) {
        uint32_t delay = d->at_ms - d->source_ms;
        measured_edge = d->source_ms;
        if (delay > max_latency) {
            max_latency = delay;
        }
    }
    if ((int32_t)(now - next_report) < 0) {
        return;
    }
    uint32_t frames = d->frames - measured_frames;
    printk("Arcade 20s: %u frames (%u.%u fps), %u bus bytes, %u spans, "
           "%u I2C errors, %u dropped ticks, "
           "%u input drops, update %u us, render %u us, input/display %u ms, motion age %u ms\n",
           frames, frames / 20U, (frames % 20U) / 2U, d->bytes - measured_bytes,
           d->spans - measured_spans, d->errors, dropped_ticks,
           input_drops(), update_us, render_us, max_latency,
           (unsigned)(arcade.motion.raw.valid ? now - arcade.motion.raw.at_ms : UINT32_MAX));
    thread_analyzer_print(0);
    measured_frames = d->frames;
    measured_bytes = d->bytes;
    measured_spans = d->spans;
    next_report = now + 20000;
    update_us = render_us = max_latency = 0;
}

static void peak(uint32_t *metric, uint32_t start)
{
    uint32_t us = k_cyc_to_us_floor32(k_cycle_get_32() - start);
    if (us > *metric) {
        *metric = us;
    }
}
#endif

static bool due(uint32_t now, uint32_t deadline)
{
    return (int32_t)(now - deadline) >= 0;
}

static bool animated(enum scene scene)
{
    return scene == BOOT || scene == LIBRARY || scene == PREVIEW || scene == PLAY || scene == RESULTS;
}

int main(void)
{
    handheld_gpio_init();
    uint32_t now = k_uptime_get_32();
    console_init(&arcade, now);
    bus_start();
    uint32_t next_sample = now, next_tick = now, next_frame = now;
    for (;;) {
        now = k_uptime_get_32();
        if (due(now, next_sample)) {
            uint8_t prior_sleep = arcade.sleep;
            input_poll(now);
            console_sample(&arcade, now);
            struct key_event event;
            while (input_next(&event)) {
                console_key(&arcade, &event);
            }
            fx_tick(now);
            if (prior_sleep && !arcade.sleep) {
                next_frame = next_tick = now;
            }
            next_sample = now + (arcade.sleep == 2 ? 30 : 5);
        }

        unsigned elapsed_steps = 0;
        while (due(now, next_tick) && elapsed_steps < 3) {
#if defined(CONFIG_ARCADE_DIAGNOSTICS)
            uint32_t start = k_cycle_get_32();
#endif
            console_update(&arcade, now);
#if defined(CONFIG_ARCADE_DIAGNOSTICS)
            peak(&update_us, start);
#endif
            next_tick += arcade.sleep == 2 ? 100 : STEP_MS;
            ++elapsed_steps;
        }
        if (due(now, next_tick)) {
#if defined(CONFIG_ARCADE_DIAGNOSTICS)
            dropped_ticks += (now - next_tick) / STEP_MS + 1;
#endif
            next_tick = now + STEP_MS;
        }

        if (due(now, next_frame)) {
            if (arcade.sleep != 2) {
                struct frame *frame = display_acquire();
                if (frame) {
#if defined(CONFIG_ARCADE_DIAGNOSTICS)
                    uint32_t start = k_cycle_get_32();
#endif
                    console_render(&arcade, frame);
#if defined(CONFIG_ARCADE_DIAGNOSTICS)
                    peak(&render_us, start);
#endif
                    uint32_t cue = arcade.scene == PLAY ? arcade.engine.run.cue : 0;
                    display_submit(frame, cue, arcade.last_edge);
                }
            }
            next_frame = now + (arcade.sleep == 2 ? 150 : animated(arcade.scene) ? 34 : 55);
        }
#if defined(CONFIG_ARCADE_DIAGNOSTICS)
        report(now);
#endif
        now = k_uptime_get_32();
        int32_t delay = MIN((int32_t)(next_sample - now), (int32_t)(next_tick - now));
        delay = MIN(delay, (int32_t)(next_frame - now));
        k_msleep(delay > 0 ? delay : 1);
    }
    return 0;
}
