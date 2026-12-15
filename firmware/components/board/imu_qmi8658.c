#include "board/imu.h"

#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "imu";

#define IMU_ADDR_PRIMARY 0x6B
#define IMU_ADDR_SECONDARY 0x6A
#define IMU_SCL_HZ 400000
#define IMU_TIMEOUT_MS 50

/* QMI8658A register map (datasheet rev. A, section 5). */
#define REG_WHO_AM_I 0x00
#define WHO_AM_I_VALUE 0x05
#define REG_CTRL1 0x02
#define CTRL1_ADDR_AUTO_INC (1u << 6) /* little-endian data when bit 5 is 0 */
#define REG_CTRL2 0x03
#define CTRL2_ACCEL_4G (0x1u << 4)   /* aFS = 001 */
#define CTRL2_ODR_125HZ 0x06u        /* aODR = 0110 */
#define REG_CTRL7 0x08
#define CTRL7_ACCEL_EN (1u << 0)
#define REG_AX_L 0x35                /* AX_L..AZ_H at 0x35..0x3A */
#define REG_RESET 0x60
#define RESET_VALUE 0xB0
#define RESET_WAIT_MS 20
#define LSB_PER_G_4G 8192.0f

static i2c_master_dev_handle_t s_dev;

static esp_err_t write_reg(uint8_t reg, uint8_t value) {
    const uint8_t buf[2] = {reg, value};
    return i2c_master_transmit(s_dev, buf, sizeof buf, IMU_TIMEOUT_MS);
}

static esp_err_t read_regs(uint8_t reg, uint8_t *out, size_t len) {
    return i2c_master_transmit_receive(s_dev, &reg, 1, out, len, IMU_TIMEOUT_MS);
}

static esp_err_t find_address(i2c_master_bus_handle_t bus, uint16_t *addr) {
    const uint16_t candidates[] = {IMU_ADDR_PRIMARY, IMU_ADDR_SECONDARY};
    for (size_t i = 0; i < sizeof candidates / sizeof candidates[0]; i++) {
        if (i2c_master_probe(bus, candidates[i], IMU_TIMEOUT_MS) == ESP_OK) {
            *addr = candidates[i];
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t board_imu_init(i2c_master_bus_handle_t bus) {
    uint16_t addr = 0;
    ESP_RETURN_ON_ERROR(find_address(bus, &addr), TAG, "QMI8658 not found at 0x6B or 0x6A");
    const i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = IMU_SCL_HZ,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &dev_cfg, &s_dev), TAG, "add device");

    uint8_t who = 0;
    ESP_RETURN_ON_ERROR(read_regs(REG_WHO_AM_I, &who, 1), TAG, "read WHO_AM_I");
    ESP_RETURN_ON_FALSE(who == WHO_AM_I_VALUE, ESP_ERR_INVALID_RESPONSE, TAG, "WHO_AM_I 0x%02x, want 0x05", who);

    ESP_RETURN_ON_ERROR(write_reg(REG_RESET, RESET_VALUE), TAG, "reset");
    vTaskDelay(pdMS_TO_TICKS(RESET_WAIT_MS));
    ESP_RETURN_ON_ERROR(write_reg(REG_CTRL1, CTRL1_ADDR_AUTO_INC), TAG, "CTRL1");
    ESP_RETURN_ON_ERROR(write_reg(REG_CTRL2, CTRL2_ACCEL_4G | CTRL2_ODR_125HZ), TAG, "CTRL2");
    ESP_RETURN_ON_ERROR(write_reg(REG_CTRL7, CTRL7_ACCEL_EN), TAG, "CTRL7");
    ESP_LOGI(TAG, "QMI8658 at 0x%02x, accel +-4 g", addr);
    return ESP_OK;
}

static float to_g(const uint8_t *lo_hi) {
    const int16_t raw = (int16_t)((uint16_t)lo_hi[0] | ((uint16_t)lo_hi[1] << 8));
    return (float)raw / LSB_PER_G_4G;
}

esp_err_t board_imu_read_accel(tc_vec3_t *out_g) {
    ESP_RETURN_ON_FALSE(out_g != NULL && s_dev != NULL, ESP_ERR_INVALID_STATE, TAG, "not initialised");
    uint8_t raw[6];
    ESP_RETURN_ON_ERROR(read_regs(REG_AX_L, raw, sizeof raw), TAG, "read accel");
    *out_g = (tc_vec3_t){to_g(&raw[0]), to_g(&raw[2]), to_g(&raw[4])};
    return ESP_OK;
}
