#include "board/display.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"

static const char *TAG = "main";

#define BOOT_BACKLIGHT_PERCENT 80

static void show_hello(void) {
    if (!lvgl_port_lock(0)) {
        ESP_LOGE(TAG, "could not take the LVGL lock");
        return;
    }
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_t *label = lv_label_create(screen);
    lv_label_set_text(label, "tomatin");
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_20, 0);
    lv_obj_center(label);
    lvgl_port_unlock();
}

void app_main(void) {
    lv_display_t *disp = NULL;
    ESP_ERROR_CHECK(board_display_init(&disp));
    board_backlight_set(BOOT_BACKLIGHT_PERCENT);
    show_hello();
    ESP_LOGI(TAG, "display up");
}
