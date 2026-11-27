add_executable(ox_test ox_test.c)
set_target_properties(ox_test PROPERTIES
  C_EXTENSIONS OFF
  COMPILE_WARNING_AS_ERROR ON)
target_compile_definitions(ox_test PRIVATE
  OX_TEST_PROJECT_VERSION="${PROJECT_VERSION}")
target_link_libraries(ox_test PRIVATE ox ox_options)
add_test(NAME ox_test COMMAND ox_test)
