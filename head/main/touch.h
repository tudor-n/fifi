// Touch + backlight in their own task. The panel's touch chip shares its I2C wires with the Pico: the stock driver
// waits for it FOREVER inside the drawing task, so a jammed bus froze her face (22 Dec). Here: 20 ms, then carry on.
#pragma once
#include "lvgl.h"
void touch_start(lv_indev_t *indev);        // display locked
int touch_fingers(void);
unsigned touch_errors(void);
void touch_backlight(int percent);          // returns at once
