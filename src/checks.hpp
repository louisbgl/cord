#pragma once

#include <charconv>
#include <concepts>
#include <string>
#include <utility>

#include "traits.hpp"

namespace cord {

// A number as people write it: the shortest text that reads back to the same value, so 0.5 and not
// 0.500000. An exponent is fine here (1e+20), it's only for messages.
template <class N>
std::string numberText(N number) {
    char buffer[64];
    const auto [end, ec] = std::to_chars(buffer, buffer + sizeof(buffer), number);
    return ec == std::errc() ? std::string(buffer, end) : "?";
}

/**
 * @brief A check that the value is at least bound: `.check(cord::min(1))`, or `.min(1)` on the member.
 *
 * On a number it bounds the value, on a std::string its length, counted in bytes like the columns of a
 * diagnostic (so "é" is 2 long).
 * @return A callable for check(): an empty string if the value passes, else the error message.
 */
template <class B>
auto min(B bound) {
    return [bound]<class V>(const V& value) -> std::string {
        // Each kind of value fills in what the message needs, so the message is written once
        bool below = false;
        std::string got;
        std::string unit;
        if constexpr (std::same_as<V, std::string>) {
            below = std::cmp_less(value.size(), bound); // size() is unsigned
            got = numberText(value.size());
            unit = " characters long";
        } else if constexpr (Integer<B> && Integer<V>) {
            below = std::cmp_less(value, bound); // -1 vs an unsigned 0 compares right, unlike <
            got = numberText(value);
        } else {
            below = value < bound;
            got = numberText(value);
        }

        if (!below) return "";
        return "Must be at least " + numberText(bound) + unit + ", got " + got;
    };
}

} // namespace cord
