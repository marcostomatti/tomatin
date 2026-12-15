#pragma once
/* The 50 Hz loop: face detection, preset arming, tilt sectors, label refresh. */
#include "boot.h"

/* Starts the engine task; b must outlive it. */
esp_err_t tc_engine_start(tc_boot_t *b);
