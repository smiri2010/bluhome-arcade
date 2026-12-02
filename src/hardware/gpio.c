#include "platform.h"

#include <errno.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>

#define HANDHELD DT_NODELABEL(arcade_hardware)
#define INPUT(index) GPIO_DT_SPEC_GET_BY_IDX(HANDHELD, input_gpios, index)

static const struct gpio_dt_spec inputs[] = {
    [UP] = INPUT(0), [DOWN] = INPUT(1), [LEFT] = INPUT(2),
    [RIGHT] = INPUT(3), [A] = INPUT(4), [B] = INPUT(5),
};
static const struct gpio_dt_spec outputs[] = {
    GPIO_DT_SPEC_GET(HANDHELD, buzzer_gpios),
    GPIO_DT_SPEC_GET(HANDHELD, red_gpios),
    GPIO_DT_SPEC_GET(HANDHELD, blue_gpios),
};
static bool input_ready[ARRAY_LEN(inputs)];
static bool output_ready[ARRAY_LEN(outputs)];

int handheld_gpio_init(void)
{
    int first_error = 0;
    for (unsigned i = 0; i < ARRAY_LEN(outputs); ++i) {
        int ret = gpio_is_ready_dt(&outputs[i])
              ? gpio_pin_configure_dt(&outputs[i], GPIO_OUTPUT_INACTIVE) : -ENODEV;
        output_ready[i] = ret == 0;
        if (ret) {
            printk("Arcade output GPIO %u: %d\n", outputs[i].pin, ret);
            first_error = first_error ? first_error : ret;
        }
    }
    int input_error = handheld_inputs_init();
    return first_error ? first_error : input_error;
}

int handheld_inputs_init(void)
{
    int first_error = 0;
    for (unsigned i = 0; i < ARRAY_LEN(inputs); ++i) {
        int ret = gpio_is_ready_dt(&inputs[i])
              ? gpio_pin_configure_dt(&inputs[i], GPIO_INPUT) : -ENODEV;
        input_ready[i] = ret == 0;
        if (ret) {
            printk("Arcade input GPIO %u: %d\n", inputs[i].pin, ret);
            first_error = first_error ? first_error : ret;
        }
    }
    return first_error;
}

int handheld_read(enum key key)
{
    return input_ready[key] ? gpio_pin_get_dt(&inputs[key]) : -ENODEV;
}

void handheld_outputs(bool buzzer, bool red, bool blue)
{
    const bool levels[] = { buzzer, red, blue };
    for (unsigned i = 0; i < ARRAY_LEN(outputs); ++i) {
        if (output_ready[i]) {
            gpio_pin_set_dt(&outputs[i], levels[i]);
        }
    }
}
