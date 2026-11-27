execute_process(COMMAND ${PROGRAM} RESULT_VARIABLE result)
if(NOT result EQUAL EXPECTED)
  message(FATAL_ERROR "${PROGRAM} exited with ${result}, expected ${EXPECTED}")
endif()
