add_executable(ox_test ox_test.c)
set_target_properties(ox_test PROPERTIES
  C_EXTENSIONS OFF
  COMPILE_WARNING_AS_ERROR ON)
target_compile_definitions(ox_test PRIVATE
  OX_TEST_PROJECT_VERSION="${PROJECT_VERSION}")
target_link_libraries(ox_test PRIVATE ox ox_options)
add_test(NAME ox_test COMMAND ox_test)

add_library(ox_compile_fail_undef OBJECT EXCLUDE_FROM_ALL
  compile_fail/undef.c)
set_target_properties(ox_compile_fail_undef PROPERTIES
  C_EXTENSIONS OFF
  COMPILE_WARNING_AS_ERROR ON)
target_link_libraries(ox_compile_fail_undef PRIVATE ox_options)
add_test(NAME ox_compile_fail_undef
  COMMAND ${CMAKE_COMMAND} --build ${PROJECT_BINARY_DIR}
    --target ox_compile_fail_undef)
set_tests_properties(ox_compile_fail_undef PROPERTIES
  PASS_REGULAR_EXPRESSION "is not defined, evaluates to")
