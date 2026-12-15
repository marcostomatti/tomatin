# Applies and loads the device config with rollback. Its own component because
# it needs both config (parsing) and assets (which itself needs config).
file(GLOB srcs "${CMAKE_CURRENT_LIST_DIR}/*.c")
idf_component_register(SRCS ${srcs} INCLUDE_DIRS "include" REQUIRES config assets)
