# Board drivers for the Waveshare ESP32-S3-Touch-LCD-1.28.
idf_component_register(
    SRCS "display.c" "i2c_bus.c" "imu_qmi8658.c" "touch.c" "calib_nvs.c" "button.c" "sha256.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_lcd esp_driver_spi esp_driver_ledc esp_driver_gpio esp_driver_i2c nvs_flash mbedtls core
    PRIV_REQUIRES log)
