file(REMOVE ${TEST_FILE})
execute_process(
  COMMAND ${TEST_EMULATOR} ${TEST_EXECUTABLE} --list
  OUTPUT_VARIABLE output
  ERROR_VARIABLE error
  RESULT_VARIABLE result)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "${TEST_EXECUTABLE} --list gave exit ${result}:\n${output}${error}")
endif()

string(REPLACE "\r" "" output "${output}")
string(REGEX REPLACE "\n$" "" output "${output}")
string(REPLACE "\n" ";" names "${output}")

set(command "")
foreach(part IN LISTS TEST_EMULATOR ITEMS ${TEST_EXECUTABLE})
  string(APPEND command " [==[${part}]==]")
endforeach()

set(content "")
foreach(name IN LISTS names)
  if(NOT name MATCHES "^[A-Za-z_][A-Za-z0-9_]*[.][A-Za-z_][A-Za-z0-9_]*$")
    message(FATAL_ERROR "${TEST_EXECUTABLE} --list gave a bad test name: '${name}'")
  endif()
  string(APPEND content
    "add_test([==[${name}]==]${command} [==[${name}]==])\n"
    "set_tests_properties([==[${name}]==] PROPERTIES TIMEOUT ${TEST_TIMEOUT})\n")
endforeach()
file(WRITE ${TEST_FILE} "${content}")
