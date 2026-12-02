#include "platform.h"

#include <string.h>

struct button {
    uint32_t at, repeat, candidate_since;
    uint8_t count;
    bool candidate, down, held;
};

static struct button buttons[KEY_COUNT];
static struct key_event queue[24];
static unsigned length, dropped;
static uint32_t held_mask;

static void enqueue(enum key key, enum key_action action, uint32_t now)
{
    if (length == ARRAY_LEN(queue)) {
        unsigned n = 0;
        while (n < length && queue[n].action < HOLD) {
            ++n;
        }
        ++dropped;
        if (n == length && action != PRESS && action != RELEASE) {
            return;
        }
        if (n == length) {
            n = 0;
        }
        memmove(&queue[n], &queue[n + 1], (length - n - 1) * sizeof(queue[0]));
        --length;
    }
    queue[length++] = (struct key_event){ key, action, now };
}

void input_poll(uint32_t now)
{
    for (enum key i = UP; i < KEY_COUNT; ++i) {
        struct button *button = &buttons[i];
        bool timed_debounce = i == A || i == B;
        int level = handheld_read(i);
        if (level < 0) {
            if (timed_debounce) {
                /* An unreadable sample breaks an in-progress debounce. */
                button->candidate = button->down;
            }
            continue;
        }
        if ((level != 0) != button->candidate) {
            button->candidate = level != 0;
            button->candidate_since = now;
            button->count = 1;
        } else if (button->count < 3) {
            ++button->count;
        }
        bool debounced = timed_debounce
                       ? now - button->candidate_since >= CONFIG_ARCADE_AB_DEBOUNCE_MS
                       : button->count == 3;
        if (debounced && button->down != button->candidate) {
            button->down = button->candidate;
            button->held = false;
            button->at = now;
            button->repeat = now + 460;
            if (button->down) {
                held_mask |= KEY_MASK(i);
                enqueue(i, PRESS, now);
            } else {
                held_mask &= ~KEY_MASK(i);
                enqueue(i, RELEASE, now);
            }
        }
        if (!button->down) {
            continue;
        }
        if (!button->held && now - button->at >= 350) {
            button->held = true;
            enqueue(i, HOLD, now);
        }
        if ((int32_t)(now - button->repeat) >= 0) {
            button->repeat = now + 110;
            enqueue(i, REPEAT, now);
        }
    }
}

bool input_next(struct key_event *event)
{
    if (!length) {
        return false;
    }
    *event = queue[0];
    memmove(queue, queue + 1, --length * sizeof(queue[0]));
    return true;
}

uint32_t input_held(void)
{
    return held_mask;
}

unsigned input_drops(void)
{
    return dropped;
}
