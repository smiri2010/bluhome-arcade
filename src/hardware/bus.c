#include "platform.h"
#include "devices.h"

#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

enum slot_state { FREE, DRAWING, PENDING, SENDING };
struct slot {
    struct frame frame;
    enum slot_state state;
    uint32_t cue, source_ms;
};

static struct slot slots[2];
static struct frame shadow;
static struct k_spinlock lock;
static struct display_info info;
static struct motion_sample motion;
static bool motion_requested;
static uint8_t power_requested;
static bool shadow_valid;
static uint32_t next_motion, motion_retry;
static uint32_t panel_retry;
static unsigned panel_faults, sensor_faults;
static bool sensor_ready;

K_SEM_DEFINE(wake, 0, 1);
K_THREAD_STACK_DEFINE(bus_stack, CONFIG_ARCADE_I2C_STACK_SIZE);
static struct k_thread bus_thread;

struct frame *display_acquire(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    struct slot *slot = NULL;
    for (unsigned i = 0; i < ARRAY_LEN(slots); ++i) {
        if (slots[i].state == FREE || (!slot && slots[i].state == PENDING)) {
            slot = &slots[i];
        }
    }
    if (slot) {
        slot->state = DRAWING;
    }
    k_spin_unlock(&lock, key);
    return slot ? &slot->frame : NULL;
}

void display_submit(struct frame *frame, uint32_t cue, uint32_t source_ms)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    for (unsigned i = 0; i < ARRAY_LEN(slots); ++i) {
        if (&slots[i].frame == frame) {
            slots[i].cue = cue;
            slots[i].source_ms = source_ms;
            slots[i].state = PENDING;
        } else if (slots[i].state == PENDING) {
            slots[i].state = FREE;
        }
    }
    k_spin_unlock(&lock, key);
    k_sem_give(&wake);
}

void display_info(struct display_info *out)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    *out = info;
    k_spin_unlock(&lock, key);
}

void display_power(uint8_t mode)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    power_requested = mode;
    k_spin_unlock(&lock, key);
    k_sem_give(&wake);
}

void bus_motion_enable(bool enabled)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    bool changed = motion_requested != enabled;
    motion_requested = enabled;
    if (!enabled) {
        motion.valid = false;
    }
    k_spin_unlock(&lock, key);
    if (changed) {
        k_sem_give(&wake);
    }
}

void bus_motion_read(struct motion_sample *out)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    *out = motion;
    k_spin_unlock(&lock, key);
}

static bool due(uint32_t now, uint32_t deadline)
{
    return (int32_t)(now - deadline) >= 0;
}

static void motion_service(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    bool enabled = motion_requested;
    k_spin_unlock(&lock, key);
    uint32_t now = k_uptime_get_32();
    if (!enabled || !due(now, next_motion)) {
        return;
    }

    if (!sensor_ready) {
        if (!due(now, motion_retry)) {
            return;
        }
        if (sensor_faults >= 2 && handheld_bus_ready()) {
            handheld_bus_recover();
        }
        if (handheld_bus_ready() && !sensor_init()) {
            sensor_ready = true;
            next_motion = k_uptime_get_32() + 100;
            return;
        }
    }

    int16_t axis[3];
    int ret = sensor_ready ? sensor_read(axis) : -ENODEV;
    now = k_uptime_get_32();
    if (ret && sensor_faults++ % 8U == 0) {
        printk("Arcade motion I2C: %d\n", ret);
    }
    key = k_spin_lock(&lock);
    motion.valid = !ret && motion_requested;
    if (!ret) {
        memcpy(motion.axis, axis, sizeof(axis));
        motion.at_ms = now;
        ++motion.seq;
        sensor_faults = 0;
    } else {
        ++info.errors;
        sensor_ready = false;
        motion_retry = now + (sensor_faults < 3 ? 250 : 1500);
    }
    k_spin_unlock(&lock, key);
    next_motion = now + 20;
}

static struct slot *take_frame(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    struct slot *slot = NULL;
    for (unsigned i = 0; i < ARRAY_LEN(slots); ++i) {
        if (slots[i].state == PENDING) {
            slots[i].state = SENDING;
            slot = &slots[i];
            break;
        }
    }
    k_spin_unlock(&lock, key);
    return slot;
}

static int flush(const struct frame *frame, uint32_t *bytes, uint32_t *spans)
{
    for (unsigned page = 0; page < OLED_PAGES; ++page) {
        const uint8_t *line = frame->data[page];
        uint8_t *prior = shadow.data[page];
        for (unsigned c = 0; c < OLED_W;) {
            if (shadow_valid && line[c] == prior[c]) {
                ++c;
                continue;
            }
            unsigned end = OLED_W;
            if (shadow_valid) {
                end = c + 1;
                /* Opening a span costs seven bytes on the wire. */
                for (unsigned i = end; i < OLED_W && i - end < 7; ++i) {
                    if (line[i] != prior[i]) {
                        end = i + 1;
                    }
                }
            }
            motion_service();
            int ret = panel_write(page, c, &line[c], end - c);
            if (ret) {
                return ret;
            }
            memcpy(&prior[c], &line[c], end - c);
            *bytes += end - c + 7;
            ++*spans;
            c = end;
        }
    }
    shadow_valid = true;
    return 0;
}

static void panel_error(int error)
{
    if (panel_faults++ % 8U == 0) {
        printk("Arcade OLED I2C: %d\n", error);
    }
    panel_retry = k_uptime_get_32() + (panel_faults < 3 ? 250 : 1500);
    shadow_valid = false;
    k_spinlock_key_t key = k_spin_lock(&lock);
    info.ready = false;
    info.cue = 0;
    ++info.errors;
    k_spin_unlock(&lock, key);
}

static void wait_for_work(bool ready)
{
    uint32_t now = k_uptime_get_32();
    int32_t delay = ready ? INT32_MAX : (int32_t)(panel_retry - now);
    k_spinlock_key_t key = k_spin_lock(&lock);
    bool sample = motion_requested;
    k_spin_unlock(&lock, key);
    if (sample) {
        int32_t motion_delay = (int32_t)(next_motion - now);
        if (!sensor_ready) {
            motion_delay = MAX(motion_delay, (int32_t)(motion_retry - now));
        }
        delay = MIN(delay, motion_delay);
    }
    k_sem_take(&wake, delay == INT32_MAX ? K_FOREVER : K_MSEC(MAX(delay, 1)));
}

static void run_bus(void *arg1, void *arg2, void *arg3)
{
    (void)arg1;
    (void)arg2;
    (void)arg3;
    k_msleep(2000);
    bool ready = false;
    uint8_t applied_power = 0;

    for (;;) {
        uint32_t now = k_uptime_get_32();
        if (!ready && due(now, panel_retry)) {
            if (panel_faults >= 2 && handheld_bus_ready()) {
                handheld_bus_recover();
            }
            int ret = handheld_bus_ready() ? panel_init() : -ENODEV;
            if (!ret) {
                ready = true;
                applied_power = 0;
            } else {
                panel_error(ret);
            }
        }
        motion_service();

        k_spinlock_key_t key = k_spin_lock(&lock);
        uint8_t power = power_requested;
        k_spin_unlock(&lock, key);
        if (ready && power != applied_power) {
            int ret = panel_power(power);
            if (ret) {
                panel_error(ret);
                ready = false;
            } else {
                applied_power = power;
            }
        }

        struct slot *slot = ready && applied_power != 2 ? take_frame() : NULL;
        if (slot) {
            uint32_t bytes = 0, spans = 0;
            int ret = flush(&slot->frame, &bytes, &spans);
            now = k_uptime_get_32();
            key = k_spin_lock(&lock);
            if (!ret) {
                info.ready = true;
                if (bytes) {
                    ++info.frames;
                    info.at_ms = now;
                    info.source_ms = slot->source_ms;
                }
                if (info.cue != slot->cue) {
                    info.cue = slot->cue;
                    info.cue_ms = now;
                }
            }
            info.bytes += bytes;
            info.spans += spans;
            slot->state = FREE;
            k_spin_unlock(&lock, key);
            if (ret) {
                panel_error(ret);
                ready = false;
            } else {
                panel_faults = 0;
            }
            continue;
        }
        wait_for_work(ready);
    }
}

void bus_start(void)
{
    k_tid_t thread = k_thread_create(&bus_thread, bus_stack, K_THREAD_STACK_SIZEOF(bus_stack),
                                    run_bus, NULL, NULL, NULL, CONFIG_MAIN_THREAD_PRIORITY + 1,
                                    0, K_NO_WAIT);
    k_thread_name_set(thread, "arcade-i2c");
}
