#include "devices.h"

#include <errno.h>
#include <string.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>

static const struct i2c_dt_spec oled = I2C_DT_SPEC_GET(DT_NODELABEL(arcade_oled));
static const struct i2c_dt_spec mpu = I2C_DT_SPEC_GET(DT_NODELABEL(arcade_mpu));

bool handheld_bus_ready(void)
{
    return i2c_is_ready_dt(&oled);
}

int handheld_bus_recover(void)
{
    return i2c_recover_bus(oled.bus);
}

static int panel_cmd(uint8_t cmd)
{
    uint8_t bytes[] = { 0x00, cmd };
    return i2c_write_dt(&oled, bytes, sizeof(bytes));
}

int panel_init(void)
{
    /* Preserve the tested SSD1306 power-up sequence and page mode. */
    static const uint8_t init[] = {
        0xae, 0xd5, 0x80, 0xa8, 0x3f, 0xd3, 0x00, 0x40,
        0x8d, 0x14, 0x20, 0x02, 0xa1, 0xc8, 0xda, 0x12,
        0x81, 0x7f, 0xd9, 0x22, 0xdb, 0x35, 0xa4, 0xa6, 0xaf,
    };
    k_msleep(200);
    for (unsigned i = 0; i < ARRAY_LEN(init); ++i) {
        int ret = panel_cmd(init[i]);
        if (ret) {
            return ret;
        }
    }
    return 0;
}

int panel_power(uint8_t mode)
{
    if (mode == 2) {
        return panel_cmd(0xae);
    }
    int ret = panel_cmd(0xaf);
    uint8_t contrast[] = { 0x00, 0x81, mode ? 0x18 : 0x7f };
    return ret ? ret : i2c_write_dt(&oled, contrast, sizeof(contrast));
}

int panel_write(unsigned page, unsigned col, const uint8_t *bytes, unsigned count)
{
    uint8_t address[] = { 0x00, 0xb0 | page, col & 0x0f, 0x10 | (col >> 4) };
    uint8_t data[OLED_W + 1] = { 0x40 };
    memcpy(&data[1], bytes, count);
    int ret = i2c_write_dt(&oled, address, sizeof(address));
    return ret ? ret : i2c_write_dt(&oled, data, count + 1);
}

int sensor_init(void)
{
    uint8_t id;
    int ret = i2c_reg_read_byte_dt(&mpu, 0x75, &id);
    if (ret) {
        return ret;
    }
    if (id != 0x70 && id != 0x71 && id != 0x73) {
        return -ENODEV;
    }
    static const uint8_t config[][2] = {
        {0x6b,1}, {0x6c,0}, {0x1a,3}, {0x1b,0}, {0x1c,0},
    };
    for (unsigned i = 0; i < ARRAY_LEN(config); ++i) {
        ret = i2c_reg_write_byte_dt(&mpu, config[i][0], config[i][1]);
        if (ret) {
            return ret;
        }
    }
    return 0;
}

int sensor_read(int16_t axis[3])
{
    uint8_t reg = 0x3b, data[6];
    int ret = i2c_write_read_dt(&mpu, &reg, 1, data, sizeof(data));
    if (!ret) {
        for (unsigned i = 0; i < 3; ++i) {
            axis[i] = (int16_t)sys_get_be16(&data[i * 2]);
        }
    }
    return ret;
}
