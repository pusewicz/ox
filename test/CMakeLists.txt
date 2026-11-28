add_executable(ox_test ox_test.c)
set_target_properties(ox_test PROPERTIES
  C_EXTENSIONS OFF
  COMPILE_WARNING_AS_ERROR ON)
target_compile_definitions(ox_test PRIVATE
  OX_TEST_PROJECT_VERSION="${PROJECT_VERSION}")
target_link_libraries(ox_test PRIVATE ox ox_options)
add_test(NAME ox_test COMMAND ox_test)

function(ox_add_compile_fail name pattern)
  add_library(ox_compile_fail_${name} OBJECT EXCLUDE_FROM_ALL
    fixtures/compile_fail/${name}.c)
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

file(GLOB ox_lint_fail_sources CONFIGURE_DEPENDS fixtures/lint_fail/*.c)
add_library(ox_lint_fail OBJECT EXCLUDE_FROM_ALL ${ox_lint_fail_sources})
set_target_properties(ox_lint_fail PROPERTIES C_EXTENSIONS OFF)
target_include_directories(ox_lint_fail SYSTEM PRIVATE fixtures/lint_system)
target_link_libraries(ox_lint_fail PRIVATE ox ox_options)

add_library(ox_lint_pass OBJECT fixtures/lint_pass/system_macros.c)
set_target_properties(ox_lint_pass PROPERTIES
  C_EXTENSIONS OFF
  COMPILE_WARNING_AS_ERROR ON)
target_include_directories(ox_lint_pass SYSTEM PRIVATE fixtures/lint_system)
target_link_libraries(ox_lint_pass PRIVATE ox ox_options)
