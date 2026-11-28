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

foreach(variable CPATH C_INCLUDE_PATH)
  string(REPLACE ":" ";" directories "$ENV{${variable}}")
  foreach(directory IN LISTS directories)
    if(EXISTS "${directory}/SDL3/SDL.h")
      message(FATAL_ERROR
        "${variable} contains ${directory}, which has SDL3 headers. The compiler "
        "searches it before the SDL that ox fetches. Unset ${variable}.")
    endif()
  endforeach()
endforeach()

include(FetchContent)
set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_TEST_LIBRARY OFF)
set(SDL_TESTS OFF)
set(SDL_EXAMPLES OFF)
set(SDL_INSTALL OFF)
FetchContent_Declare(SDL3
  URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.20/SDL3-3.4.20.tar.gz
  URL_HASH SHA256=f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f
  SYSTEM
  EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(SDL3)

add_library(ox
  src/app.c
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
target_compile_features(ox PUBLIC c_std_23)
target_compile_definitions(ox PUBLIC OX_DEBUG=${ox_debug})
target_link_libraries(ox PUBLIC SDL3::SDL3-static)
target_link_libraries(ox PRIVATE ox_options)

if(OX_BUILD_TESTS)
  enable_testing()
  add_subdirectory(test)
endif()
