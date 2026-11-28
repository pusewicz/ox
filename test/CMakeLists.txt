set(ox_test_timeout 10)

add_library(ox_test_helper OBJECT test_helper.c)
set_target_properties(ox_test_helper PROPERTIES
  C_EXTENSIONS OFF
  COMPILE_WARNING_AS_ERROR ON)
target_include_directories(ox_test_helper PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ox_test_helper PUBLIC ox PRIVATE ox_options)

function(ox_add_test_executable name)
  add_executable(${name} ${ARGN})
  set_target_properties(${name} PROPERTIES
    C_EXTENSIONS OFF
    COMPILE_WARNING_AS_ERROR ON)
  target_link_libraries(${name} PRIVATE ox_test_helper ox_options)
endfunction()

function(ox_discover_tests target)
  set(tests_file ${CMAKE_CURRENT_BINARY_DIR}/${target}_tests.cmake)
  set(include_file ${CMAKE_CURRENT_BINARY_DIR}/${target}_include.cmake)
  get_property(emulator TARGET ${target} PROPERTY CROSSCOMPILING_EMULATOR)
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND}
      -D TEST_EXECUTABLE=$<TARGET_FILE:${target}>
      -D "TEST_EMULATOR=${emulator}"
      -D TEST_FILE=${tests_file}
      -D TEST_TIMEOUT=${ox_test_timeout}
      -P ${PROJECT_SOURCE_DIR}/cmake/test_helper_discover.cmake
    BYPRODUCTS ${tests_file}
    VERBATIM)
  file(WRITE ${include_file}
    "if(EXISTS [==[${tests_file}]==])\n"
    "  include([==[${tests_file}]==])\n"
    "else()\n"
    "  add_test(${target}_NOT_BUILT ${target}_NOT_BUILT)\n"
    "endif()\n")
  set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES ${include_file})
endfunction()

ox_add_test_executable(ox_test
  ox/types_test.c
  ox/version_test.c)
target_compile_definitions(ox_test PRIVATE
  OX_TEST_PROJECT_VERSION="${PROJECT_VERSION}")
ox_discover_tests(ox_test)

ox_add_test_executable(ox_test_helper_fixture
  fixtures/test_helper/second_test.c
  fixtures/test_helper/first_test.c)
ox_add_test_executable(ox_test_helper_empty fixtures/test_helper/empty.c)
ox_add_test_executable(ox_test_helper_duplicate
  fixtures/test_helper/duplicate/b/same_test.c
  fixtures/test_helper/duplicate/a/same_test.c)

function(ox_add_test_helper_test name target result)
  add_test(NAME test_helper.${name}
    COMMAND ${CMAKE_COMMAND}
      -D TEST_EXECUTABLE=$<TARGET_FILE:${target}>
      "-DTEST_EMULATOR=$<TARGET_PROPERTY:${target},CROSSCOMPILING_EMULATOR>"
      "-DTEST_ARGS=${ARGN}"
      -D EXPECT_RESULT=${result}
      -D EXPECT_FILE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/test_helper/expected/${name}.txt
      -P ${PROJECT_SOURCE_DIR}/cmake/test_helper_expect.cmake)
  set_tests_properties(test_helper.${name} PROPERTIES TIMEOUT ${ox_test_timeout})
endfunction()

ox_add_test_helper_test(list ox_test_helper_fixture 0 --list)
ox_add_test_helper_test(run_all ox_test_helper_fixture 1)
ox_add_test_helper_test(run_named ox_test_helper_fixture 1 second.passes first.check_fails)
ox_add_test_helper_test(run_suite ox_test_helper_fixture 1 second)
ox_add_test_helper_test(unknown_test ox_test_helper_fixture 1 first.missing)
ox_add_test_helper_test(unknown_suite ox_test_helper_fixture 1 missing)
ox_add_test_helper_test(unknown_option ox_test_helper_fixture 1 --bogus)
ox_add_test_helper_test(empty ox_test_helper_empty 1)
ox_add_test_helper_test(duplicate ox_test_helper_duplicate 1)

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
