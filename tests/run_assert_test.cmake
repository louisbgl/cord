# Runs PROGRAM, which must stop on a CORD_ASSERT, and passes if its output matches EXPECTED.
# A script rather than a plain ctest test: ctest calls any program killed by abort() a crash, whatever it printed.
# Usage: cmake -DPROGRAM=<path> -DEXPECTED=<regex> -P run_assert_test.cmake

execute_process(COMMAND "${PROGRAM}" RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)

if(result EQUAL 0)
    message(FATAL_ERROR "The program should have stopped on a CORD_ASSERT, but it ran to the end.\n${out}${err}")
endif()
if(NOT "${out}${err}" MATCHES "${EXPECTED}")
    message(FATAL_ERROR "The program stopped, but not with the expected message.\nExpected: ${EXPECTED}\nGot: ${out}${err}")
endif()
message(STATUS "Stopped as expected: ${err}")
