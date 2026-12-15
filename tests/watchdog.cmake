execute_process(COMMAND "${TEST_BIN}" stall RESULT_VARIABLE result TIMEOUT 8)
if(NOT result STREQUAL "6")
 message(FATAL_ERROR "Expected watchdog exit 6, got ${result}")
endif()
