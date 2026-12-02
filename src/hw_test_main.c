#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include "test.h"

int main(void)
{
    k_msleep(2000);
    int b = i2c_test_init();
    int o = b ? b : oled_test();
    oled_log("Handheld test\nI2C init: %d\nOLED init: %d\n", b, o);
    int g = gpio_test_init();
    oled_log("GPIO init: %d\n", g);
    if (!g) {
        outputs_test();
    }
    int m = b ? b : mpu_init();
    oled_log("MPU init: %d\n", m);
    int64_t next = 0;
    for (;;) {
        if (!g) {
            inputs_poll();
        }
        if (!m && k_uptime_get() >= next) {
            int r = mpu_read();
            if (r) {
                oled_log("MPU error: %d\n", r);
            }
            next = k_uptime_get() + 2000;
        }
        k_msleep(10);
    }
    return 0;
}
