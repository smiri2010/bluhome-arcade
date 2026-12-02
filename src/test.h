#pragma once
#define OLED_SH1106 0
#define BUZZER_PASSIVE 0
#define OLED_ADDR 0x3c
#define MPU_ADDR 0x68
int gpio_test_init(void);
void outputs_test(void);
void inputs_poll(void);
int i2c_test_init(void);
int oled_test(void);
int mpu_init(void);
int mpu_read(void);

void oled_log(const char *fmt, ...);
