#include "board/i2c_bus.h"

#define PIN_I2C_SDA 6
#define PIN_I2C_SCL 7
#define I2C_GLITCH_IGNORE_CNT 7

esp_err_t board_i2c_init(i2c_master_bus_handle_t *out) {
    const i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_I2C_SDA,
        .scl_io_num = PIN_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = I2C_GLITCH_IGNORE_CNT,
        .flags.enable_internal_pullup = true,
    };
    return i2c_new_master_bus(&cfg, out);
}
