#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>
#include <errno.h>
#include "platform.h"
#include "test.h"
static const struct device *const gpio = DEVICE_DT_GET(DT_NODELABEL(gpio0));
static const int rgb[] = {0, 2, 3};
static const char *const button_names[KEY_COUNT] = {
    [UP] = "UP", [DOWN] = "DOWN", [LEFT] = "LEFT", [RIGHT] = "RIGHT",
    [A] = "ACTION", [B] = "BACK",
};
int gpio_test_init(void)
{
    if (!device_is_ready(gpio))
        return -ENODEV;
    int r;
    for (int i = 0; i < 3; i++)
    {
        if (rgb[i] < 0)
            continue;
        r = gpio_pin_configure(gpio, rgb[i], GPIO_OUTPUT_HIGH);
        if (r)
            return r;
    }
    r = gpio_pin_configure(gpio, 21, GPIO_OUTPUT_LOW);
    if (r)
        return r;
    return handheld_inputs_init();
}
void outputs_test(void)
{
    const char *names[] = {"RED", "GREEN", "YELLOW", "BLUE", "MAGENTA", "CYAN", "WHITE"};
    oled_log("GREEN pin unknown\n");
    for (unsigned mask = 1; mask < 8; mask++)
    {
        if (mask & BIT(1))
            continue;
        oled_log("RGB %s\n", names[mask - 1]);
        for (int i = 0; i < 3; i++)
            if (rgb[i] >= 0)
                gpio_pin_set_raw(gpio, rgb[i], !(mask & BIT(i)));
        k_msleep(500);
    }
    for (int i = 0; i < 3; i++)
        if (rgb[i] >= 0)
            gpio_pin_set_raw(gpio, rgb[i], 1);
    oled_log("Buzzer test\n");
    for (int i = 0; i < 3; i++)
    {
#if BUZZER_PASSIVE
        for (int j = 0; j < 300; j++)
        {
            gpio_pin_set_raw(gpio, 21, 1);
            k_busy_wait(250);
            gpio_pin_set_raw(gpio, 21, 0);
            k_busy_wait(250);
        }
#else
        gpio_pin_set_raw(gpio, 21, 1);
        k_msleep(150);
        gpio_pin_set_raw(gpio, 21, 0);
#endif
        k_msleep(150);
    }
}
void inputs_poll(void)
{
    input_poll(k_uptime_get_32());
    struct key_event event;
    while (input_next(&event))
    {
        if (event.action == PRESS || event.action == RELEASE)
        {
            oled_log("%s: %s\n", button_names[event.key],
                     event.action == PRESS ? "PRESSED" : "RELEASED");
        }
    }
}
