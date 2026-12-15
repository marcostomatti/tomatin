#include "board/display.h"
#include "boot.h"
#include "bringup_task.h"
#include "engine.h"
#include "selftest.h"
#include "sdkconfig.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"

static const char *TAG = "main";

#define BOOT_BACKLIGHT_PERCENT 80

void app_main(void) {
    lv_display_t *disp = NULL;
    ESP_ERROR_CHECK(board_display_init(&disp));
    board_backlight_set(BOOT_BACKLIGHT_PERCENT);
#if CONFIG_TC_BRINGUP
    ESP_ERROR_CHECK(bringup_start(disp));
#else
    static tc_boot_t boot;
    ESP_ERROR_CHECK(tc_boot(disp, &boot));
#if CONFIG_TC_SELFTEST
    tc_selftest_run(&boot); /* instead of the engine loop */
#else
    ESP_ERROR_CHECK(tc_engine_start(&boot));
#endif
#endif
    ESP_LOGI(TAG, "display up");
}
