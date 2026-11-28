add_executable(ox_test ox_test.c)
set_target_properties(ox_test PROPERTIES
  C_EXTENSIONS OFF
  COMPILE_WARNING_AS_ERROR ON)
target_compile_definitions(ox_test PRIVATE
  OX_TEST_PROJECT_VERSION="${PROJECT_VERSION}")
target_link_libraries(ox_test PRIVATE ox ox_options)
add_test(NAME ox_test COMMAND ox_test)

add_executable(ox_memory_test memory_test.c)
set_target_properties(ox_memory_test PROPERTIES
  C_EXTENSIONS OFF
  COMPILE_WARNING_AS_ERROR ON)
target_link_libraries(ox_memory_test PRIVATE ox ox_options)
add_test(NAME ox_memory_test COMMAND ox_memory_test)

add_executable(ox_memory_fatal_test memory_fatal_test.c)
set_target_properties(ox_memory_fatal_test PROPERTIES
  C_EXTENSIONS OFF
  COMPILE_WARNING_AS_ERROR ON)
target_link_libraries(ox_memory_fatal_test PRIVATE ox ox_options)

set(ox_fatal_leak
  "ox: fatal: tracer 'leaky' leaked 24 bytes in 1 allocation")
set(ox_fatal_free_with_wrong_size
  "ox: fatal: tracer 'sized': free of 8 bytes with alignment 8 at [^\n]*, but the block has 16 bytes with alignment 8")
set(ox_fatal_resize_with_wrong_size
  "ox: fatal: tracer 'resized': resize of 32 bytes with alignment 8 at [^\n]*, but the block has 16 bytes with alignment 8")
set(ox_fatal_free_through_other_tracer
  "ox: fatal: tracer 'other': free of [^\n]*, but the block does not belong to this tracer")
foreach(scenario IN ITEMS
    leak
    free_with_wrong_size
    resize_with_wrong_size
    free_through_other_tracer)
  add_test(NAME ox_memory_fatal_${scenario} COMMAND ox_memory_fatal_test ${scenario})
  set_tests_properties(ox_memory_fatal_${scenario} PROPERTIES
    PASS_REGULAR_EXPRESSION "${ox_fatal_${scenario}}"
    FAIL_REGULAR_EXPRESSION "ox-test: returned")
endforeach()

set(ox_nm "${CMAKE_NM}")
if(NOT ox_nm)
  get_filename_component(ox_compiler_dir "${CMAKE_C_COMPILER}" DIRECTORY)
  find_program(OX_NM_PROGRAM NAMES llvm-nm nm HINTS "${ox_compiler_dir}" REQUIRED)
  set(ox_nm "${OX_NM_PROGRAM}")
endif()

add_test(NAME ox_allocation_gate
  COMMAND ${CMAKE_COMMAND}
    "-DOX_NM=${ox_nm}"
    "-DOX_OBJECTS=$<JOIN:$<TARGET_OBJECTS:ox>,|>"
    "-DOX_ALLOWED=^heap\\.c\\.(o|obj)$"
    -P ${PROJECT_SOURCE_DIR}/cmake/check_allocation_calls.cmake)

add_library(ox_gate_fixture STATIC gate/allowed.c gate/forbidden.c)
set_target_properties(ox_gate_fixture PROPERTIES
  C_EXTENSIONS OFF
  COMPILE_WARNING_AS_ERROR ON)
target_link_libraries(ox_gate_fixture PRIVATE ox ox_options)
add_test(NAME ox_allocation_gate_rejects_forbidden_call
  COMMAND ${CMAKE_COMMAND}
    "-DOX_NM=${ox_nm}"
    "-DOX_OBJECTS=$<JOIN:$<TARGET_OBJECTS:ox_gate_fixture>,|>"
    "-DOX_ALLOWED=^allowed\\.c\\.(o|obj)$"
    -P ${PROJECT_SOURCE_DIR}/cmake/check_allocation_calls.cmake)
set_tests_properties(ox_allocation_gate_rejects_forbidden_call PROPERTIES
  PASS_REGULAR_EXPRESSION "forbidden\\.c\\.(o|obj): (__imp_)?_?malloc"
  FAIL_REGULAR_EXPRESSION "allowed\\.c\\.(o|obj):")

if(NOT EMSCRIPTEN)
  add_executable(ox_app_test ox_app_test.c)
  set_target_properties(ox_app_test PROPERTIES
    C_EXTENSIONS OFF
    COMPILE_WARNING_AS_ERROR ON)
  target_include_directories(ox_app_test PRIVATE ${PROJECT_SOURCE_DIR}/src)
  target_link_libraries(ox_app_test PRIVATE ox ox_options)
  add_test(NAME ox_app_test COMMAND ox_app_test)

  foreach(program quit fail)
    add_executable(ox_program_${program} programs/${program}.c)
    set_target_properties(ox_program_${program} PROPERTIES
      C_EXTENSIONS OFF
      COMPILE_WARNING_AS_ERROR ON)
    target_link_libraries(ox_program_${program} PRIVATE ox ox_options)
  endforeach()
  add_test(NAME ox_program_quit_exits_with_0 COMMAND ox_program_quit)
  add_test(NAME ox_program_fail_exits_with_1
    COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:ox_program_fail> -DEXPECTED=1
      -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_exit.cmake)

  set_tests_properties(ox_app_test ox_program_quit_exits_with_0 ox_program_fail_exits_with_1
    PROPERTIES
      ENVIRONMENT "SDL_ASSERT=abort;ASAN_OPTIONS=exitcode=99;LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/lsan.supp:print_suppressions=0"
      TIMEOUT 60)
endif()

function(ox_add_compile_fail name pattern)
  add_library(ox_compile_fail_${name} OBJECT EXCLUDE_FROM_ALL
    compile_fail/${name}.c)
  set_target_properties(ox_compile_fail_${name} PROPERTIES
    C_EXTENSIONS OFF
    COMPILE_WARNING_AS_ERROR ON)
  target_link_libraries(ox_compile_fail_${name} PRIVATE ox ox_options)
  add_test(NAME ox_compile_fail_${name}
    COMMAND ${CMAKE_COMMAND} --build ${PROJECT_BINARY_DIR}
      --target ox_compile_fail_${name})
  set_tests_properties(ox_compile_fail_${name} PROPERTIES
    PASS_REGULAR_EXPRESSION "${pattern}")
endfunction()

ox_add_compile_fail(undef "is not defined, evaluates to")
ox_add_compile_fail(countof_pointer "ox_countof needs an array")

file(GLOB ox_lint_fail_sources CONFIGURE_DEPENDS lint_fail/*.c)
add_library(ox_lint_fail OBJECT EXCLUDE_FROM_ALL ${ox_lint_fail_sources})
set_target_properties(ox_lint_fail PROPERTIES C_EXTENSIONS OFF)
target_include_directories(ox_lint_fail SYSTEM PRIVATE lint_system)
target_link_libraries(ox_lint_fail PRIVATE ox ox_options)

add_library(ox_lint_pass OBJECT lint_pass/system_macros.c)
set_target_properties(ox_lint_pass PROPERTIES
  C_EXTENSIONS OFF
  COMPILE_WARNING_AS_ERROR ON)
target_include_directories(ox_lint_pass SYSTEM PRIVATE lint_system)
target_link_libraries(ox_lint_pass PRIVATE ox ox_options)
