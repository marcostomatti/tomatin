# Host (Mac/Linux) unit tests for the pure firmware components.
# Build:  cmake -S firmware/test_host -B build/host && cmake --build build/host
# Run:    ctest --test-dir build/host --output-on-failure
cmake_minimum_required(VERSION 3.16)

# Some Command Line Tools installs default to a newer SDK than their linker can
# read ("tapi error: unknown architecture"). The MacOSX.sdk link points at the
# SDK that matches the tools, so prefer it unless a sysroot was given.
if(CMAKE_HOST_APPLE AND NOT CMAKE_OSX_SYSROOT
   AND EXISTS "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk")
  set(CMAKE_OSX_SYSROOT "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk" CACHE PATH "macOS SDK")
endif()

project(tc_host_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(DEFINED ENV{IDF_PATH})
  set(TC_IDF_PATH "$ENV{IDF_PATH}")
else()
  set(TC_IDF_PATH "$ENV{HOME}/esp/esp-idf")
endif()
set(TC_UNITY_DIR "${TC_IDF_PATH}/components/unity/unity/src")
if(NOT EXISTS "${TC_UNITY_DIR}/unity.c")
  message(FATAL_ERROR "Unity not found at ${TC_UNITY_DIR}. Install ESP-IDF v6.1.1 (plan Task 0) or set IDF_PATH.")
endif()

option(TC_COVERAGE "Build with clang source-based coverage" OFF)
if(TC_COVERAGE)
  add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
  add_link_options(-fprofile-instr-generate)
endif()

set(TC_WARNINGS -Wall -Wextra -Werror)
set(TC_COMPONENTS "${CMAKE_CURRENT_LIST_DIR}/../components")

add_library(unity STATIC "${TC_UNITY_DIR}/unity.c")
target_include_directories(unity PUBLIC "${TC_UNITY_DIR}")

# tc_add_component(<name> <dir>): a static library from every .c in the component dir.
function(tc_add_component name dir)
  file(GLOB srcs "${dir}/*.c")
  add_library(${name} STATIC ${srcs})
  target_include_directories(${name} PUBLIC "${dir}/include")
  target_compile_options(${name} PRIVATE ${TC_WARNINGS})
  target_compile_definitions(${name} PUBLIC TC_HOST_TEST=1)
endfunction()

tc_add_component(tc_core "${TC_COMPONENTS}/core")
target_link_libraries(tc_core PUBLIC m)

enable_testing()

# tc_add_test(<test_name> <libs...>): one executable per test_*.c file.
function(tc_add_test name)
  add_executable(${name} "${name}.c")
  target_link_libraries(${name} PRIVATE ${ARGN} unity)
  target_compile_options(${name} PRIVATE ${TC_WARNINGS})
  add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}")
endfunction()

tc_add_test(test_vec3 tc_core)
tc_add_test(test_face_detector tc_core)
tc_add_test(test_tilt tc_core)
tc_add_test(test_face_view tc_core)
tc_add_test(test_still tc_core)
tc_add_test(test_calib_map tc_core)
tc_add_test(test_binding tc_core)

# yyjson: vendored, compiled without our -Werror (upstream code), reader only.
add_library(tc_yyjson STATIC "${TC_COMPONENTS}/yyjson/yyjson.c")
target_include_directories(tc_yyjson PUBLIC "${TC_COMPONENTS}/yyjson")
target_compile_definitions(tc_yyjson PUBLIC YYJSON_DISABLE_WRITER=1 YYJSON_DISABLE_UTILS=1)

tc_add_component(tc_config "${TC_COMPONENTS}/config")
target_link_libraries(tc_config PUBLIC tc_core tc_yyjson)

tc_add_test(test_config_parse tc_config)

tc_add_component(tc_assets "${TC_COMPONENTS}/assets")
target_link_libraries(tc_assets PUBLIC tc_config)

tc_add_test(test_asset_store tc_assets)

tc_add_component(tc_config_store "${TC_COMPONENTS}/config_store")
target_link_libraries(tc_config_store PUBLIC tc_config tc_assets)

tc_add_test(test_config_store tc_config_store)

# The engine's value provider is plain C in main/.
add_library(tc_engine_values STATIC "${TC_COMPONENTS}/../main/engine_values.c")
target_include_directories(tc_engine_values PUBLIC "${TC_COMPONENTS}/../main")
target_compile_options(tc_engine_values PRIVATE ${TC_WARNINGS})
target_link_libraries(tc_engine_values PUBLIC tc_config)
tc_add_test(test_engine_values tc_engine_values)
