#pragma once

#include <string>

#include <catch2/catch_tostring.hpp>

#include "span.hpp"

/**
 * @brief Prints a span as `1:5-1:9` in failed checks, instead of Catch's `{?}`.
 *
 * Apart from test_helpers.hpp, which the error gallery uses without Catch.
 */
template <>
struct Catch::StringMaker<cord::Span> {
    static std::string convert(const cord::Span& span) {
        return std::to_string(span.line) + ":" + std::to_string(span.column) + "-"
             + std::to_string(span.end_line) + ":" + std::to_string(span.end_column);
    }
};
