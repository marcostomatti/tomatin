idf_component_register(
    SRCS "main.c" "bringup_task.c" "boot.c" "engine.c" "engine_values.c" "selftest.c" "selftest_util.c"
    INCLUDE_DIRS "."
    REQUIRES board ui core config config_store assets esp_timer nvs_flash littlefs esp_lvgl_port heap
    EMBED_TXTFILES "default_config.json" "selftest_a.json" "selftest_b.json" "selftest_c.json")

# The storage partition is flashed with data/ (config/active.json) by idf.py flash.
littlefs_create_partition_image(storage ../data FLASH_IN_PROJECT)
