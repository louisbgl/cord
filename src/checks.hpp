#pragma once

#include <charconv>
#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "compile_error.hpp"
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

// A value as people read it in a message: a string in quotes, a number as numberText() writes it.
template <class X>
std::string valueText(const X& value) {
    if constexpr (std::convertible_to<const X&, std::string_view>)
        return "\"" + std::string(std::string_view(value)) + "\"";
    else
        return numberText(value);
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

// What an empty {} becomes in a call to oneOf(): it can't deduce a list type, but it can build an empty
// struct. A list with elements can't, so only {} picks the overloads taking this.
struct NoChoices {};

// Never compiles, to say what's wrong with oneOf({}) instead of "no matching function"
template <class Never = void>
auto oneOf(NoChoices) {
    static_assert(never<Never>, CORD_COMPILE_ERROR(
        "oneOf({}) has no choices: no value could ever pass.\n"
        "List the allowed values, e.g. oneOf({\"easy\", \"hard\"})."));
    return [](const auto&) -> std::string { return ""; };
}

/**
 * @brief A check that the value is one of the choices: `.check(cord::oneOf({"easy", "hard"}))`, or
 * `.oneOf({"easy", "hard"})` on the member.
 *
 * Works on strings, integers and floats. An empty list is a compile error.
 * @return A callable for check(): an empty string if the value passes, else the error message.
 */
template <class E>
auto oneOf(std::initializer_list<E> choices) {
    // Copied into a vector: an initializer_list only points to a temporary array, which is gone
    // once the describe() line ends, long before the check runs
    return [choices = std::vector<E>(choices)]<class V>(const V& value) -> std::string {
        for (const E& choice : choices) {
            if constexpr (Integer<E> && Integer<V>) {
                if (std::cmp_equal(value, choice)) return ""; // -1 vs an unsigned value, like min()
            } else {
                if (value == choice) return "";
            }
        }

        std::string list;
        for (const E& choice : choices) list += (list.empty() ? "" : ", ") + valueText(choice);
        return "Must be one of " + list + ", got " + valueText(value);
    };
}

/**
 * @brief What cord::each() returns. A named type and not a lambda: that's how an Each inside another one
 * is recognized, so that its failures each get the outer index too, see items().
 */
template <class F>
struct Each {
    F check;

    /** @brief One message per failing element, each starting with its index path. */
    template <class V>
    std::vector<std::string> items(const std::vector<V>& values) const {
        std::vector<std::string> failures;
        for (std::size_t i = 0; i < values.size(); i++) {
            const std::string index = "[" + std::to_string(i) + "]";
            // A nested Each hands over its failures one by one, so each gets this index too. Joined
            // into one string, only the first would.
            if constexpr (requires { check.items(values[i]); }) {
                for (const std::string& failure : check.items(values[i])) failures.push_back(index + failure);
            } else {
                const std::string failure = check(values[i]);
                if (!failure.empty()) failures.push_back(index + " " + failure);
            }
        }
        return failures;
    }

    /** @brief The check itself, as check() calls it: every failure, joined by "; ". */
    template <class V>
    std::string operator()(const std::vector<V>& values) const {
        std::string joined = "";
        for (const std::string& failure : items(values)) {
            if (!joined.empty()) joined += "; ";
            joined += failure;
        }
        return joined;
    }
};

/**
 * @brief A check applied to every element of a vector: `.check(cord::each(cord::min(1)))`, or
 * `.each(cord::min(1))` on the member. Takes any check, built-in or your own.
 *
 * Every failing element is reported in one error, after its index: `[1] Must be at least 1, got 0; [3] ...`.
 * Nests for vectors of vectors, `cord::each(cord::each(cord::min(0)))`, with the full index: `[2][1] ...`.
 * @return A callable for check(): an empty string if every element passes, else the error message.
 */
template <class F>
auto each(F check) {
    return Each<F>{check};
}

} // namespace cord
