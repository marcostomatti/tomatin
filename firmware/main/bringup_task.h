#pragma once
#include "esp_err.h"
#include "lvgl.h"

/* Starts the 50 Hz IMU task that drives the bring-up screen. */
esp_err_t bringup_start(lv_display_t *disp);
