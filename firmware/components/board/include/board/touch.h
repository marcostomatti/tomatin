#pragma once
/* CST816S touch controller (0x15, INT 5, RST 13), registered with LVGL. */
#include "driver/i2c_master.h"
#include "esp_err.h"
#include "lvgl.h"

esp_err_t board_touch_init(i2c_master_bus_handle_t bus, lv_display_t *disp, lv_indev_t **out);
