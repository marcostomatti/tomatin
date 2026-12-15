# Screens built with LVGL.
file(GLOB srcs "${CMAKE_CURRENT_LIST_DIR}/*.c")
idf_component_register(SRCS ${srcs} INCLUDE_DIRS "include" REQUIRES core config assets board esp_lvgl_port)
