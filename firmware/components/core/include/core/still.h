#pragma once
/* Stillness check for calibration: a run of samples that all stay close to
 * their mean means the device is resting on a face. */
#include <stdbool.h>
#include <stddef.h>
#include "core/vec3.h"

/* True when every sample is within max_dev_g of the mean; the mean goes to
 * *mean_out either way. False for an empty run. */
bool tc_still_mean(const tc_vec3_t *samples, size_t n, float max_dev_g, tc_vec3_t *mean_out);
