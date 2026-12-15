# yyjson 0.13.0, vendored unmodified (see README.md). Reader only: the device
# parses configs and never serialises JSON, so the writer and the JSON
# pointer/patch utilities are compiled out.
idf_component_register(SRCS "yyjson.c" INCLUDE_DIRS ".")
target_compile_definitions(${COMPONENT_LIB} PUBLIC YYJSON_DISABLE_WRITER=1 YYJSON_DISABLE_UTILS=1)
