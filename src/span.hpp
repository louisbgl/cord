#pragma once

#include <cstddef>
#include <optional>

namespace cord {

/**
 * @brief Where something is in the source, from its first character to one past its last.
 *
 * Lines and columns are 1-based, columns counted in bytes. A value can cover several lines
 * (an array or an object), a single token never does.
 * All zero means no position, like an absent key or a value built for writing.
 */
struct Span {
    std::size_t line = 0;
    std::size_t column = 0;
    std::size_t end_line = 0;
    std::size_t end_column = 0;

    bool operator==(const Span&) const = default;
};

/**
 * @brief Where a value that was read is in the source, and where its key is.
 *
 * An array element has no key: key is empty and only value is set.
 */
struct Location {
    std::optional<Span> key;
    Span value;

    bool operator==(const Location&) const = default;
};

} // namespace cord
