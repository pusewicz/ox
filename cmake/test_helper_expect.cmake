execute_process(
  COMMAND ${TEST_EMULATOR} ${TEST_EXECUTABLE} ${TEST_ARGS}
  OUTPUT_VARIABLE actual
  ERROR_VARIABLE actual
  RESULT_VARIABLE result)
string(REPLACE "\r\n" "\n" actual "${actual}")
string(REPLACE "\\" "/" actual "${actual}")
string(REGEX REPLACE "[^\n]*/test/fixtures/" "test/fixtures/" actual "${actual}")

file(READ ${EXPECT_FILE} expected)
string(REPLACE "\r\n" "\n" expected "${expected}")

if(NOT result STREQUAL EXPECT_RESULT OR NOT actual STREQUAL expected)
  message("--- expected, exit ${EXPECT_RESULT}\n${expected}--- actual, exit ${result}\n${actual}")
  message(FATAL_ERROR "The exit code or the output is not equal to ${EXPECT_FILE}.")
endif()
