# Pure logic: content-addressed asset files over POSIX file calls (LittleFS on
# the device, a temp directory in host tests).
file(GLOB srcs "${CMAKE_CURRENT_LIST_DIR}/*.c")
idf_component_register(SRCS ${srcs} INCLUDE_DIRS "include" REQUIRES config)
