add_executable(ox_test ox_test.c)
set_target_properties(ox_test PROPERTIES
  C_EXTENSIONS OFF
  COMPILE_WARNING_AS_ERROR ON)
target_compile_definitions(ox_test PRIVATE
  OX_TEST_PROJECT_VERSION="${PROJECT_VERSION}")
target_link_libraries(ox_test PRIVATE ox ox_options)
add_test(NAME ox_test COMMAND ox_test)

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
    target_link_libraries(ox_program_${program} PRIVATE ox)
  endforeach()
  add_test(NAME ox_program_quit_exits_with_0
    COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:ox_program_quit> -DEXPECTED=0
      -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_exit.cmake)
  add_test(NAME ox_program_fail_exits_with_1
    COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:ox_program_fail> -DEXPECTED=1
      -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_exit.cmake)

  if(OX_SANITIZE)
    set(ox_app_test_timeout 300)
  else()
    set(ox_app_test_timeout 60)
  endif()
  set_tests_properties(ox_app_test ox_program_quit_exits_with_0 ox_program_fail_exits_with_1
    PROPERTIES
      ENVIRONMENT "SDL_ASSERT=abort;LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/lsan.supp:print_suppressions=0"
      TIMEOUT ${ox_app_test_timeout})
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
