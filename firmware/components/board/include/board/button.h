#pragma once
/* The BOOT button (GPIO0, active low). It reaches the outside through a pin
 * hole in the case: 3 s re-enters calibration, 10 s clears an alarm. */
#include <stdbool.h>
#include "esp_err.h"

esp_err_t board_button_init(void);
bool board_boot_pressed(void);
