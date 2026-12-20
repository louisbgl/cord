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
 * On a number it bounds the value. On a std::string it bounds the length, counted in bytes like the
 * columns of a diagnostic (so "é" is 2 long), and on a std::vector the number of elements.
 * @return A callable for check(): an empty string if the value passes, else the error message.
 */
template <class B>
auto min(B bound) {
    return [bound]<class V>(const V& value) -> std::string {
        // Each kind of value fills in what the message needs, so the message is written once
        bool below = false;
        std::string got;
        std::string verb = "be";
        std::string unit;
        if constexpr (std::same_as<V, std::string> || is_vector<V>) {
            below = std::cmp_less(value.size(), bound); // size() is unsigned
            got = numberText(value.size());
            verb = "have";
            unit = std::same_as<V, std::string> ? " character" : " element";
            if (bound != 1) unit += "s";
        } else if constexpr (Integer<B> && Integer<V>) {
            below = std::cmp_less(value, bound); // -1 vs an unsigned 0 compares right, unlike <
            got = numberText(value);
        } else {
            below = value < bound;
            got = numberText(value);
        }

        if (!below) return "";
        return "Must " + verb + " at least " + numberText(bound) + unit + ", got " + got;
    };
}

/**
 * @brief A check that the value is at most bound: `.check(cord::max(65535))`, or `.max(65535)` on the member.
 *
 * Same rules as min(): a number is bounded itself, a std::string by its length in bytes, a std::vector by
 * its number of elements.
 * @return A callable for check(): an empty string if the value passes, else the error message.
 */
template <class B>
auto max(B bound) {
    return [bound]<class V>(const V& value) -> std::string {
        // Each kind of value fills in what the message needs, so the message is written once
        bool above = false;
        std::string got;
        std::string verb = "be";
        std::string unit;
        if constexpr (std::same_as<V, std::string> || is_vector<V>) {
            above = std::cmp_greater(value.size(), bound); // size() is unsigned
            got = numberText(value.size());
            verb = "have";
            unit = std::same_as<V, std::string> ? " character" : " element";
            if (bound != 1) unit += "s";
        } else if constexpr (Integer<B> && Integer<V>) {
            above = std::cmp_greater(value, bound); // -1 vs an unsigned 0 compares right, unlike >
            got = numberText(value);
        } else {
            above = value > bound;
            got = numberText(value);
        }

        if (!above) return "";
        return "Must " + verb + " at most " + numberText(bound) + unit + ", got " + got;
    };
}

} // namespace cord
