#ifndef ARCADE_DEVICES_H
#define ARCADE_DEVICES_H

#include "gfx.h"

bool handheld_bus_ready(void);
int handheld_bus_recover(void);
int panel_init(void);
int panel_power(uint8_t mode);
int panel_write(unsigned page, unsigned col, const uint8_t *bytes, unsigned count);
int sensor_init(void);
int sensor_read(int16_t axis[3]);

#endif
