function(ox_test_target target)
  set_target_properties(${target} PROPERTIES
    C_EXTENSIONS OFF
    COMPILE_WARNING_AS_ERROR ON)
  target_link_libraries(${target} PRIVATE ox_options)
endfunction()

add_library(ox_test_support STATIC check.c probe.c)
ox_test_target(ox_test_support)
target_link_libraries(ox_test_support PUBLIC ox)

add_executable(ox_test ox_test.c)
ox_test_target(ox_test)
target_compile_definitions(ox_test PRIVATE
  OX_TEST_PROJECT_VERSION="${PROJECT_VERSION}")
target_link_libraries(ox_test PRIVATE ox_test_support)
add_test(NAME ox_test COMMAND ox_test)

foreach(name IN ITEMS memory arena)
  add_executable(ox_${name}_test ${name}_test.c)
  ox_test_target(ox_${name}_test)
  target_link_libraries(ox_${name}_test PRIVATE ox_test_support)
  add_test(NAME ox_${name}_test COMMAND ox_${name}_test)
endforeach()

add_executable(ox_memory_fatal_test memory_fatal_test.c)
ox_test_target(ox_memory_fatal_test)
target_link_libraries(ox_memory_fatal_test PRIVATE ox)

set(ox_fatal_leak
  "ox: fatal: tracer 'leaky' leaked 24 bytes in 1 allocation")
set(ox_fatal_free_with_wrong_size
  "ox: fatal: tracer 'sized': free of 8 bytes with alignment 8 at [^\n]*, but the block has 16 bytes with alignment 8")
set(ox_fatal_resize_with_wrong_size
  "ox: fatal: tracer 'resized': resize of 32 bytes with alignment 8 at [^\n]*, but the block has 16 bytes with alignment 8")
set(ox_fatal_free_through_other_tracer
  "ox: fatal: tracer 'other': free of [^\n]*, but the block does not belong to this tracer")
set(ox_fatal_make_without_memory
  "ox: fatal: out of memory: [0-9]+ bytes from allocator 'failing'")
set(ox_fatal_arena_overflow
  "ox: fatal: arena 'spill': push of 13 bytes at [^\n]* wrote past its end|AddressSanitizer: use-after-poison")
set(ox_fatal_arena_overflow_found_by_reset "${ox_fatal_arena_overflow}")
set(ox_fatal_arena_overflow_found_by_destroy "${ox_fatal_arena_overflow}")
set(ox_fatal_arena_overflow_found_by_free "${ox_fatal_arena_overflow}")
set(ox_fatal_arena_free_with_wrong_size
  "ox: fatal: arena 'sized': free of 8 bytes with alignment 8 at [^\n]*, but the push has 16 bytes with alignment 8")
set(ox_fatal_arena_rewind_to_stale_mark
  "ox: fatal: arena 'stale': rewind to a mark that is not valid for this arena")
set(ox_fatal_arena_rewind_to_mark_reused_by_push "${ox_fatal_arena_rewind_to_stale_mark}")
set(ox_fatal_arena_rewind_to_mark_before_resize "${ox_fatal_arena_rewind_to_stale_mark}")
set(ox_fatal_arena_rewind_to_other_arena_mark
  "ox: fatal: arena 'second': rewind to a mark that is not valid for this arena")
set(ox_fatal_arena_budget_below_fixed_cost
  "ox: fatal: arena 'tiny': budget of 1 bytes is not above the fixed cost of [0-9]+ bytes")
set(ox_fatal_arena_read_after_reset
  "AddressSanitizer: use-after-poison")
set(ox_fatal_scenarios
  leak
  free_with_wrong_size
  resize_with_wrong_size
  free_through_other_tracer
  make_without_memory
  arena_overflow_found_by_reset
  arena_overflow_found_by_destroy
  arena_overflow_found_by_free
  arena_free_with_wrong_size
  arena_rewind_to_stale_mark
  arena_rewind_to_mark_reused_by_push
  arena_rewind_to_mark_before_resize
  arena_rewind_to_other_arena_mark
  arena_budget_below_fixed_cost)
if(OX_SANITIZE)
  list(APPEND ox_fatal_scenarios arena_read_after_reset)
endif()
foreach(scenario IN LISTS ox_fatal_scenarios)
  add_test(NAME ox_memory_fatal_${scenario} COMMAND ox_memory_fatal_test ${scenario})
  set_tests_properties(ox_memory_fatal_${scenario} PROPERTIES
    PASS_REGULAR_EXPRESSION "${ox_fatal_${scenario}}"
    FAIL_REGULAR_EXPRESSION "ox-test: returned")
endforeach()

add_test(NAME ox_memory_arena_push_above_budget_is_logged
  COMMAND ox_memory_fatal_test arena_push_above_budget_is_logged)
set_tests_properties(ox_memory_arena_push_above_budget_is_logged PROPERTIES
  PASS_REGULAR_EXPRESSION "ox: arena 'budget': push of 1000 bytes at [^\n]* goes above the budget of [0-9]+ bytes"
  FAIL_REGULAR_EXPRESSION "did not fail|ox: fatal")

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
ox_test_target(ox_gate_fixture)
add_test(NAME ox_allocation_gate_rejects_forbidden_call
  COMMAND ${CMAKE_COMMAND}
    "-DOX_NM=${ox_nm}"
    "-DOX_OBJECTS=$<JOIN:$<TARGET_OBJECTS:ox_gate_fixture>,|>"
    "-DOX_ALLOWED=^allowed\\.c\\.(o|obj)$"
    -P ${PROJECT_SOURCE_DIR}/cmake/check_allocation_calls.cmake)
set_tests_properties(ox_allocation_gate_rejects_forbidden_call PROPERTIES
  PASS_REGULAR_EXPRESSION "forbidden\\.c\\.(o|obj): (__imp_)?_?malloc"
  FAIL_REGULAR_EXPRESSION "allowed\\.c\\.(o|obj):")

add_library(ox_compile_fail_undef OBJECT EXCLUDE_FROM_ALL
  compile_fail/undef.c)
ox_test_target(ox_compile_fail_undef)
add_test(NAME ox_compile_fail_undef
  COMMAND ${CMAKE_COMMAND} --build ${PROJECT_BINARY_DIR}
    --target ox_compile_fail_undef)
set_tests_properties(ox_compile_fail_undef PROPERTIES
  PASS_REGULAR_EXPRESSION "is not defined, evaluates to")
