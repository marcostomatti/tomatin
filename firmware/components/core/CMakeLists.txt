# Pure logic: no ESP-IDF or LVGL headers. Also built for the host by test_host/.
file(GLOB srcs "${CMAKE_CURRENT_LIST_DIR}/*.c")
idf_component_register(SRCS ${srcs} INCLUDE_DIRS "include")
