#include "board/touch.h"

#include "esp_check.h"
#include "esp_lcd_touch_cst816s.h"
#include "esp_lvgl_port.h"

static const char *TAG = "touch";

#define PIN_TOUCH_INT 5
#define PIN_TOUCH_RST 13
#define TOUCH_RES 240

esp_err_t board_touch_init(i2c_master_bus_handle_t bus, lv_display_t *disp, lv_indev_t **out) {
    ESP_RETURN_ON_FALSE(out != NULL && disp != NULL, ESP_ERR_INVALID_ARG, TAG, "bad arguments");
    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_io_i2c_config_t io_cfg = ESP_LCD_TOUCH_IO_I2C_CST816S_CONFIG();
    io_cfg.scl_speed_hz = 400000;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c(bus, &io_cfg, &io), TAG, "touch io");

    const esp_lcd_touch_config_t tp_cfg = {
        .x_max = TOUCH_RES,
        .y_max = TOUCH_RES,
        .rst_gpio_num = PIN_TOUCH_RST,
        .int_gpio_num = PIN_TOUCH_INT,
        .levels = {.reset = 0, .interrupt = 0},
        .flags = {.swap_xy = 0, .mirror_x = 0, .mirror_y = 0},
    };
    esp_lcd_touch_handle_t tp = NULL;
    ESP_RETURN_ON_ERROR(esp_lcd_touch_new_i2c_cst816s(io, &tp_cfg, &tp), TAG, "cst816s");

    const lvgl_port_touch_cfg_t touch_cfg = {.disp = disp, .handle = tp};
    lv_indev_t *indev = lvgl_port_add_touch(&touch_cfg);
    ESP_RETURN_ON_FALSE(indev != NULL, ESP_FAIL, TAG, "lvgl touch");
    *out = indev;
    return ESP_OK;
}
