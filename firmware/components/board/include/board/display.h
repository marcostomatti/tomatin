#pragma once
/* GC9A01 round display (240x240) driven through LVGL, plus its backlight. */
#include <stdint.h>
#include "esp_err.h"
#include "lvgl.h"

/* Initialises SPI, the GC9A01 panel, the LVGL port and the backlight PWM.
 * The backlight starts off; call board_backlight_set to turn it on. */
esp_err_t board_display_init(lv_display_t **out_disp);

/* Backlight brightness, 0..100 percent (values above 100 are clamped). */
void board_backlight_set(uint8_t percent);
