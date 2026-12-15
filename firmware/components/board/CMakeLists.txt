# Board drivers for the Waveshare ESP32-S3-Touch-LCD-1.28.
idf_component_register(
    SRCS "display.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_lcd esp_driver_spi esp_driver_ledc esp_driver_gpio
    PRIV_REQUIRES log)
