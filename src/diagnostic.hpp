#pragma once

#include <ostream>
#include <string>

#include "span.hpp"

namespace cord {

/**
 * @brief An Error makes the config invalid, a Warning leaves the result usable.
 */
enum class Severity {
    Error,
    Warning,
};

/**
 * @brief A problem found in a config, in any stage.
 */
struct Diagnostic {
    Severity severity;
    Span span;
    std::string path; // Such as entities[0].pos.x. Empty for syntax errors.
    std::string message;
};

/**
 * @brief Formats a diagnostic for people to read, e.g. ``[CORD] Error 1:5 `port`: Expected an integer``.
 *
 * Only the start of the span is shown. The position is left out when there is none (0:0, like an
 * absent key), the path when it is empty.
 */
inline std::string toString(const Diagnostic& diagnostic) {
    const Span& span = diagnostic.span;
    std::string text = diagnostic.severity == Severity::Error ? "[CORD] Error" : "[CORD] Warning";
    if (span.line != 0) text += " " + std::to_string(span.line) + ":" + std::to_string(span.column);
    if (!diagnostic.path.empty()) text += " `" + diagnostic.path + "`";
    return text + ": " + diagnostic.message;
}

/** @brief Writes the diagnostic as toString() formats it. */
inline std::ostream& operator<<(std::ostream& stream, const Diagnostic& diagnostic) {
    return stream << toString(diagnostic);
}

} // namespace cord
