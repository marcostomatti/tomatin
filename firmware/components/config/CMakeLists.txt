# Pure logic: config model, parsing, validation and storage. Also built for the host.
file(GLOB srcs "${CMAKE_CURRENT_LIST_DIR}/*.c")
idf_component_register(SRCS ${srcs} INCLUDE_DIRS "include" REQUIRES core yyjson)
