#include "platform.h"

#include <stdlib.h>
#include <string.h>

static int tilt(int32_t value)
{
    const int dead_zone = 470;
    if (abs(value) <= dead_zone) {
        return 0;
    }
    int magnitude = clamp_int((abs(value) - dead_zone) / 55, 0, 127);
    return value < 0 ? -magnitude : magnitude;
}

void motion_update(struct motion *m, const struct calibration *c, uint32_t now)
{
    struct motion_sample sample;
    bus_motion_read(&sample);
    m->fresh = sample.valid && sample.seq != m->raw.seq;
    if (m->fresh) {
        for (unsigned axis = 0; axis < 3; ++axis) {
            int32_t reading = sample.axis[axis];
            if (m->raw.valid && sample.at_ms - m->raw.at_ms < 150) {
                m->filtered[axis] += (reading - m->filtered[axis]) / 4;
            } else {
                m->filtered[axis] = reading;
            }
        }
    }
    m->raw = sample;
    m->usable = c->valid && sample.valid && now - sample.at_ms <= 150;
    m->tilt_x = m->usable ? tilt((m->filtered[c->axis_x] - c->zero[c->axis_x]) * c->sign_x) : 0;
    m->tilt_y = m->usable ? tilt((m->filtered[c->axis_y] - c->zero[c->axis_y]) * c->sign_y) : 0;
}

void calibration_start(struct calibrator *cal)
{
    cal->samples = 0;
    cal->rejected = false;
    cal->collecting = true;
    memset(cal->sum, 0, sizeof(cal->sum));
    for (unsigned i = 0; i < 3; ++i) {
        cal->low[i] = INT16_MAX;
        cal->high[i] = INT16_MIN;
    }
}

static unsigned dominant(const int16_t *zero, const int16_t *point)
{
    unsigned axis = 0;
    for (unsigned i = 1; i < 3; ++i) {
        if (abs(point[i] - zero[i]) > abs(point[axis] - zero[axis])) {
            axis = i;
        }
    }
    return axis;
}

bool calibration_update(struct calibrator *cal, const struct motion *m, struct calibration *out)
{
    if (!cal->collecting || !m->fresh) {
        return false;
    }
    for (unsigned i = 0; i < 3; ++i) {
        int16_t value = m->raw.axis[i];
        if (value < cal->low[i]) {
            cal->low[i] = value;
        }
        if (value > cal->high[i]) {
            cal->high[i] = value;
        }
        cal->sum[i] += value;
    }
    if (++cal->samples < 20) {
        return false;
    }
    cal->collecting = false;
    for (unsigned i = 0; i < 3; ++i) {
        if (cal->high[i] - cal->low[i] > 1900) {
            cal->rejected = true;
            return false;
        }
        cal->points[cal->phase][i] = cal->sum[i] / 20;
    }
    if (cal->phase < 2) {
        ++cal->phase;
        return false;
    }
    const int16_t *zero = cal->points[0], *right = cal->points[1], *down = cal->points[2];
    unsigned x = dominant(zero, right), y = dominant(zero, down);
    int dx = right[x] - zero[x], dy = down[y] - zero[y];
    if (x == y || abs(dx) < 2200 || abs(dy) < 2200) {
        cal->phase = 0;
        cal->rejected = true;
        return false;
    }
    *out = (struct calibration){
        .zero = {zero[0], zero[1], zero[2]}, .axis_x = x, .axis_y = y,
        .sign_x = dx < 0 ? -1 : 1, .sign_y = dy < 0 ? -1 : 1, .valid = 1,
    };
    return true;
}
