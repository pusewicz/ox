cmake_minimum_required(VERSION 3.28)
project(ox VERSION 0.1.0 LANGUAGES C)

option(OX_BUILD_TESTS "Build ox tests" ${PROJECT_IS_TOP_LEVEL})
option(OX_SANITIZE "Build with ASan and UBSan" OFF)

set(OX_DEBUG AUTO CACHE STRING "ox debug checks: AUTO (on in the Debug config), ON, or OFF")
set_property(CACHE OX_DEBUG PROPERTY STRINGS AUTO ON OFF)
if(OX_DEBUG STREQUAL "AUTO")
  set(ox_debug "$<CONFIG:Debug>")
elseif(OX_DEBUG)
  set(ox_debug 1)
else()
  set(ox_debug 0)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(CMAKE_C_COMPILER_ID STREQUAL "GNU"
    AND CMAKE_C_COMPILER_VERSION VERSION_LESS 15)
  message(FATAL_ERROR "ox needs GCC 15 or newer (docs/adr/0001)")
endif()
if(CMAKE_C_COMPILER_ID STREQUAL "Clang"
    AND CMAKE_C_COMPILER_VERSION VERSION_LESS 20)
  message(FATAL_ERROR "ox needs Clang 20 or newer (docs/adr/0001)")
endif()
if(CMAKE_C_COMPILER_ID STREQUAL "MSVC")
  message(FATAL_ERROR "ox needs clang-cl on Windows (docs/adr/0001)")
endif()

add_library(ox_options INTERFACE)
target_compile_features(ox_options INTERFACE c_std_23)
if(CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  target_compile_options(ox_options INTERFACE /W4)
else()
  target_compile_options(ox_options INTERFACE -Wall -Wextra)
endif()
target_compile_options(ox_options INTERFACE
  -Wpedantic
  -Wconversion
  -Wshadow
  -Wundef
  -Wstrict-prototypes
  -Wmissing-prototypes)
if(OX_SANITIZE)
  target_compile_options(ox_options INTERFACE
    -fsanitize=address,undefined
    -fno-omit-frame-pointer
    -fno-sanitize-recover=all)
  target_link_options(ox_options INTERFACE -fsanitize=address,undefined)
endif()

configure_file(cmake/version.h.in
  ${PROJECT_BINARY_DIR}/include/ox/version.h @ONLY)

add_library(ox
  src/arena.c
  src/fatal.c
  src/heap.c
  src/memory.c
  src/ox.c
  src/tracer.c)
add_library(ox::ox ALIAS ox)
set_target_properties(ox PROPERTIES
  C_EXTENSIONS OFF
  COMPILE_WARNING_AS_ERROR ON)
target_include_directories(ox PUBLIC
  ${PROJECT_SOURCE_DIR}/include
  ${PROJECT_BINARY_DIR}/include)
target_compile_definitions(ox PUBLIC OX_DEBUG=${ox_debug})
target_link_libraries(ox PRIVATE ox_options)

if(OX_BUILD_TESTS)
  enable_testing()
  add_subdirectory(test)
endif()
