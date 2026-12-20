include(FetchContent)

FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.7.1
)
FetchContent_MakeAvailable(Catch2)

# Runtime tests
set(TEST_SOURCES
    test_lexer.cpp
    test_parser.cpp
    test_converter.cpp
    test_struct.cpp
    test_cord.cpp
    test_write.cpp
)

add_executable(cord_tests ${TEST_SOURCES})
target_link_libraries(cord_tests PRIVATE cord Catch2::Catch2WithMain)

if(CORD_COVERAGE)
    target_compile_options(cord_tests PRIVATE --coverage -O0 -g)
    target_link_options(cord_tests PRIVATE --coverage)
endif()

include(CTest)
include(Catch)
catch_discover_tests(cord_tests)

# Every user-facing message in one place, to read and judge them
add_executable(error_gallery error_gallery.cpp)
target_link_libraries(error_gallery PRIVATE cord)

# Assert tests: a describe() mistake cord can only see at runtime, like a bad key. Each one is a small
# program that must stop with this message, which names the line of the faulty add().
function(cord_add_assert_test name message)
    add_executable(assert_fail_${name} assert_fail/${name}.cpp)
    target_link_libraries(assert_fail_${name} PRIVATE cord)
    add_test(NAME "assert_fail: ${name}"
        COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:assert_fail_${name}> -DEXPECTED=${message}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/run_assert_test.cmake)
endfunction()

cord_add_assert_test(key_empty "key_empty.cpp:14: \\[CORD\\] A key can't be empty") # line 14: the faulty add()
cord_add_assert_test(key_reserved "\"true\" can't be a key")
cord_add_assert_test(key_space "\"max players\" isn't a valid key")
cord_add_assert_test(key_digit_first "\"2fast\" isn't a valid key")
cord_add_assert_test(key_dot "\"db.host\" isn't a valid key")
cord_add_assert_test(key_twice "\"port\" is added twice in this struct")

# Compile-fail tests: code cord must refuse, with its own message and not just any compiler error.
# Each one is a target left out of the normal build. ctest builds it, and looks for the message in the output.
function(cord_add_compile_fail_test name message)
    add_library(compile_fail_${name} OBJECT EXCLUDE_FROM_ALL compile_fail/${name}.cpp)
    target_link_libraries(compile_fail_${name} PRIVATE cord)
    add_test(NAME "compile_fail: ${name}"
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target compile_fail_${name} --config $<CONFIG>)
    set_tests_properties("compile_fail: ${name}" PROPERTIES
        PASS_REGULAR_EXPRESSION "${message}"
        RESOURCE_LOCK cord_build_dir) # ctest -j must not run two builds in the same folder
endfunction()

cord_add_compile_fail_test(unsupported_member "This member's type can't be read")
cord_add_compile_fail_test(required_optional "A std::optional member can't be required")
cord_add_compile_fail_test(defaulted_optional "A std::optional member can't be defaulted")
cord_add_compile_fail_test(required_defaulted "A member can't be both required")
cord_add_compile_fail_test(defaulted_required "A member can't be both required")
cord_add_compile_fail_test(oneof_empty "oneOf\\(\\{\\}\\) has no choices")
cord_add_compile_fail_test(check_oneof_empty "oneOf\\(\\{\\}\\) has no choices")
cord_add_compile_fail_test(min_bool "min\\(\\) works on numbers, strings")
cord_add_compile_fail_test(check_min_bool "min\\(\\) works on numbers, strings")
cord_add_compile_fail_test(max_string_float_bound "max\\(\\)'s bound doesn't fit this member")
cord_add_compile_fail_test(min_number_string_bound "min\\(\\)'s bound doesn't fit this member")
cord_add_compile_fail_test(oneof_vector "oneOf\\(\\) works on strings and numbers")
cord_add_compile_fail_test(oneof_wrong_kind "oneOf\\(\\)'s choices don't fit this member")
cord_add_compile_fail_test(each_not_vector "each\\(\\) works on vectors")
cord_add_compile_fail_test(each_element_bool "min\\(\\) works on numbers, strings")
