#pragma once
/* On-device resource tests (CONFIG_TC_SELFTEST): screen soak, config soak,
 * asset removal and quota. Prints SELFTEST PASS / FAIL lines and a final
 * SELFTEST DONE pass=<n> fail=<n>. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "boot.h"

/* Runs the four tests against the mounted storage; true when all pass. */
bool tc_selftest_run(tc_boot_t *b);

/* Writes an LVGL 9 binary image (header + RGB565 pixels) of one colour.
 * Returns the bytes written, or 0 when cap is too small. */
size_t tc_selftest_make_image(uint8_t *buf, size_t cap, uint16_t w, uint16_t h, uint16_t rgb565);
