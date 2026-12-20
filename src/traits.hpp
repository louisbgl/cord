#pragma once

#include <concepts>
#include <optional>
#include <vector>

// Traits and concepts that only describe types. Nothing from cord in here, so any file can include it.

namespace cord {

/** @brief An integer type holding numbers. `bool` and the character types do not count. */
template <class T>
concept Integer = std::integral<T>
    && !std::same_as<T, bool>
    && !std::same_as<T, char>
    && !std::same_as<T, wchar_t>
    && !std::same_as<T, char8_t>
    && !std::same_as<T, char16_t>
    && !std::same_as<T, char32_t>;

/** @brief A type holding numbers: an Integer or a floating point type. */
template <class T>
concept Number = Integer<T> || std::floating_point<T>;

/** @brief Whether T is a std::optional. The standard library has no trait for it. */
template <class T> inline constexpr bool is_optional = false;
template <class T> inline constexpr bool is_optional<std::optional<T>> = true;

/** @brief Whether T is a std::vector. The standard library has no trait for it. */
template <class T> inline constexpr bool is_vector = false;
template <class T> inline constexpr bool is_vector<std::vector<T>> = true;

/** @brief The type a member's checks receive: M itself, or the value inside for a std::optional. */
template <class M> struct checked { using type = M; };
template <class M> struct checked<std::optional<M>> { using type = M; };
template <class M> using checked_t = typename checked<M>::type;

} // namespace cord
