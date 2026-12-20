#pragma once

// Tools to turn a misuse of cord into a compile error that says what's wrong, instead of a wall of
// template errors. Nothing from cord in here, so any file can include it.

// Makes a static_assert message stand out in the compiler's output. Takes a string literal.
#define CORD_COMPILE_ERROR(message)                                                         \
    "\n\n"                                                                                  \
    "===================================== CORD =====================================\n"    \
    message "\n"                                                                            \
    "================================================================================\n"

namespace cord {

/**
 * @brief Always false, for a static_assert that must fire only if its template is used.
 *
 * A plain `static_assert(false)` fires as soon as the template is read, on older compilers. Depending on
 * a template parameter delays it until the template is instantiated.
 */
template <class...> inline constexpr bool never = false;

} // namespace cord
