#include "board/button.h"

#include "driver/gpio.h"

#define PIN_BOOT GPIO_NUM_0

esp_err_t board_button_init(void) {
    const gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << PIN_BOOT,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    return gpio_config(&cfg);
}

bool board_boot_pressed(void) {
    return gpio_get_level(PIN_BOOT) == 0;
}
