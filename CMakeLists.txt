cmake_minimum_required(VERSION 3.21)
project(cord VERSION 2.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Compiler warnings
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(cord INTERFACE)

if(PROJECT_IS_TOP_LEVEL)
    set(CORD_TOP_LEVEL ON)
else()
    set(CORD_TOP_LEVEL OFF)
endif()

# A project pulling cord in (FetchContent, add_subdirectory) gets the generated single header
# at the repo root by default. Working on cord itself uses the separate headers in src/.
if(CORD_TOP_LEVEL)
    set(CORD_DEFAULT_SINGLE_HEADER OFF)
else()
    set(CORD_DEFAULT_SINGLE_HEADER ON)
endif()

option(CORD_SINGLE_HEADER "Build against the generated cord.hpp at the repo root" ${CORD_DEFAULT_SINGLE_HEADER})
option(CORD_BUILD_TESTS "Build tests" ${CORD_TOP_LEVEL})
option(CORD_BUILD_EXAMPLES "Build examples" ${CORD_TOP_LEVEL})

# CI commits the generated header on main only, so a branch or an old commit may not have it.
if(CORD_SINGLE_HEADER AND NOT EXISTS ${PROJECT_SOURCE_DIR}/cord.hpp)
    message(WARNING "cord: no generated cord.hpp at the repo root, using the headers in src/ instead. "
                    "Generate it with: python3 scripts/gen_single_header.py")
    set(CORD_SINGLE_HEADER OFF)
endif()

if(CORD_SINGLE_HEADER)
    target_include_directories(cord INTERFACE ${PROJECT_SOURCE_DIR})
else()
    target_include_directories(cord INTERFACE ${PROJECT_SOURCE_DIR}/src)
endif()

# The tests reach into the lexer and parser headers, which only exist separately in src/.
if(CORD_SINGLE_HEADER AND CORD_BUILD_TESTS)
    message(STATUS "CORD_SINGLE_HEADER: skipping the tests, they need the headers in src/")
    set(CORD_BUILD_TESTS OFF)
endif()

if(CORD_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

option(CORD_COVERAGE "Enable coverage reporting" OFF)

if(CORD_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)

    if(CORD_COVERAGE)
        set(COVERAGE_INFO ${CMAKE_BINARY_DIR}/coverage.info)
        set(COVERAGE_HTML ${CMAKE_BINARY_DIR}/coverage_html)

        add_custom_target(coverage
            COMMAND ctest --test-dir ${CMAKE_BINARY_DIR} --output-on-failure
            COMMAND lcov --capture --directory ${CMAKE_BINARY_DIR} --output-file ${COVERAGE_INFO} --quiet --ignore-errors gcov,gcov
            COMMAND lcov --remove ${COVERAGE_INFO} "*/catch2/*" "*/c++/*"
                --output-file ${COVERAGE_INFO} --quiet --ignore-errors unused
            COMMAND lcov --summary ${COVERAGE_INFO}
            DEPENDS cord_tests
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            COMMENT "Running tests and printing coverage summary"
        )

        add_custom_target(coverage-html
            COMMAND ctest --test-dir ${CMAKE_BINARY_DIR} --output-on-failure
            COMMAND lcov --capture --directory ${CMAKE_BINARY_DIR} --output-file ${COVERAGE_INFO} --quiet --ignore-errors gcov,gcov
            COMMAND lcov --remove ${COVERAGE_INFO} "*/catch2/*" "*/c++/*"
                --output-file ${COVERAGE_INFO} --quiet --ignore-errors unused
            COMMAND genhtml ${COVERAGE_INFO} --output-directory ${COVERAGE_HTML} --quiet
            COMMAND ${CMAKE_COMMAND} -E echo "Report: ${COVERAGE_HTML}/index.html"
            DEPENDS cord_tests
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            COMMENT "Generating HTML coverage report"
        )
    endif()
endif()
