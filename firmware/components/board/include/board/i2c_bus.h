#pragma once
/* The shared I2C bus (I2C0, SDA 6, SCL 7, 400 kHz): touch and IMU. */
#include "driver/i2c_master.h"
#include "esp_err.h"

esp_err_t board_i2c_init(i2c_master_bus_handle_t *out);
