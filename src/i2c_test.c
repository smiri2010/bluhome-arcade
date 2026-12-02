#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/printk.h>
#include <errno.h>
#include <string.h>
#include "test.h"
static const struct device *const bus = DEVICE_DT_GET(DT_NODELABEL(i2c0));
int i2c_test_init(void) { return device_is_ready(bus) ? 0 : -ENODEV; }
static int cmd(uint8_t c)
{
    uint8_t b[] = {0, c};
    return i2c_write(bus, b, 2, OLED_ADDR);
}
#include <stdarg.h>
#include <stdbool.h>
#include "font.h"
static char lines[8][21];
static unsigned row, col;
static bool pending_newline;
static bool ready;
static int redraw(void)
{
    for (unsigned p = 0; p < 8; p++)
    {
        uint8_t buf[129] = {0x40};
        for (unsigned x = 0; x < 21; x++)
        {
            unsigned ch = (unsigned char)lines[p][x];
            if (ch < 32 || ch > 126)
                ch = 32;
            memcpy(buf + 1 + x * 6, font[ch - 32], 6);
        }
        int r = cmd(0xb0 | p);
        if (r)
            return r;
        r = cmd(OLED_SH1106 ? 2 : 0);
        if (r)
            return r;
        r = cmd(0x10);
        if (r)
            return r;
        r = i2c_write(bus, buf, sizeof(buf), OLED_ADDR);
        if (r)
            return r;
    }
    return 0;
}
static void newline(void)
{
    col = 0;
    if (row < 7)
        row++;
    else
    {
        memmove(lines[0], lines[1], 7 * 21);
        memset(lines[7], 0, 21);
    }
}
void oled_log(const char *fmt, ...)
{
    char buf[160];
    va_list ap;
    va_start(ap, fmt);
    vsnprintk(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (!ready)
    {
        printk("%s", buf);
        return;
    }
    for (const char *p = buf; *p; p++)
    {
        if (pending_newline)
        {
            newline();
            pending_newline = false;
        }
        if (*p == '\n')
        {
            pending_newline = true;
            continue;
        }
        if (col == 21)
            newline();
        lines[row][col++] = *p;
    }
    int r = redraw();
    if (r)
        printk("OLED write error: %d\n", r);
}
int oled_test(void)
{
    k_msleep(200);
    const uint8_t init[] = {0xae, 0xd5, 0x80, 0xa8, 0x3f, 0xd3, 0, 0x40,
#if OLED_SH1106
                            0xad, 0x8b,
#else
                            0x8d, 0x14, 0x20, 0x02,
#endif
                            0xa1, 0xc8, 0xda, 0x12, 0x81, 0x7f, 0xd9, 0x22, 0xdb, 0x35, 0xa4, 0xa6, 0xaf};
    for (unsigned i = 0; i < sizeof(init); i++)
    {
        int r = cmd(init[i]);
        if (r)
            return r;
    }
    int r = redraw();
    ready = (r == 0);
    return r;
}
int mpu_init(void)
{
    uint8_t id;
    int r = i2c_reg_read_byte(bus, MPU_ADDR, 0x75, &id);
    if (r)
        return r;
    oled_log("MPU WHO_AM_I=0x%02x\n", id);
    if (id != 0x71 && id != 0x70 && id != 0x73)
        return -ENODEV;
    const uint8_t cfg[][2] = {{0x6b, 1}, {0x6c, 0}, {0x1a, 3}, {0x1b, 0}, {0x1c, 0}};
    for (int i = 0; i < 5; i++)
    {
        r = i2c_reg_write_byte(bus, MPU_ADDR, cfg[i][0], cfg[i][1]);
        if (r)
            return r;
    }
    k_msleep(100);
    return 0;
}
int mpu_read(void)
{
    uint8_t reg = 0x3b, b[14];
    int r = i2c_write_read(bus, MPU_ADDR, &reg, 1, b, sizeof(b));
    if (r)
        return r;
    oled_log("ACC %d %d %d\nGYR %d %d %d\n", (int16_t)sys_get_be16(b), (int16_t)sys_get_be16(b + 2), (int16_t)sys_get_be16(b + 4), (int16_t)sys_get_be16(b + 8), (int16_t)sys_get_be16(b + 10), (int16_t)sys_get_be16(b + 12));
    return 0;
}
