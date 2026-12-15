#pragma once
/* Guided face calibration. */
#include <stddef.h>
#include "config/config_model.h"

/* Blocking: for each face from start_index, asks for it on screen, waits until
 * the device has left the previous face and then been still for 1 s, records
 * the mean gravity and flashes the screen. Saves to NVS after every face, so
 * an interrupted run resumes. Call from a task, never from the LVGL task. */
void ui_calib_run(const tc_config_t *cfg, size_t start_index);
