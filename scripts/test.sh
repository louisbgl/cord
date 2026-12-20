#!/bin/sh
# Builds cord and runs every test: the unit tests, the compile-fail tests and the assert tests.
# Extra arguments go to ctest, e.g. to run only some tests: scripts/test.sh -R min
# Usage: scripts/test.sh [ctest arguments]

set -e
cd "$(dirname "$0")/.."

cmake -S . -B build -DCORD_BUILD_TESTS=ON > /dev/null
cmake --build build --parallel
ctest --test-dir build --parallel --output-on-failure "$@"
