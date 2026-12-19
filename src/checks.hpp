#pragma once

#include <charconv>
#include <string>
#include <type_traits>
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
 * @return A callable for check(): an empty string if the value passes, else the error message.
 */
template <class B>
auto min(B bound) {
    return [bound]<class V>(const V& value) -> std::string {
        bool below = false;
        if constexpr (std::is_integral_v<B> && std::is_integral_v<V>)
            below = std::cmp_less(value, bound); // -1 vs an unsigned 0 compares right, unlike <
        else
            below = value < bound;

        if (!below) return "";
        return "Must be at least " + numberText(bound) + ", got " + numberText(value);
    };
}

} // namespace cord
