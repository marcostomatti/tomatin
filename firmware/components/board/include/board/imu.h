#pragma once
/* QMI8658 accelerometer on the shared I2C bus. Only the accelerometer is used. */
#include "core/vec3.h"
#include "driver/i2c_master.h"
#include "esp_err.h"

/* Probes 0x6B then 0x6A, checks WHO_AM_I, resets, and enables the
 * accelerometer at +-4 g, 125 Hz. */
esp_err_t board_imu_init(i2c_master_bus_handle_t bus);

/* One accelerometer reading in g. */
esp_err_t board_imu_read_accel(tc_vec3_t *out_g);
