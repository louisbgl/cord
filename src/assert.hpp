#pragma once

#include <cstdlib>
#include <iostream>
#include <source_location>
#include <string>

// For mistakes in the code using cord, found when it runs: a describe() with a bad key, for example.
// Like assert: in a debug build it prints what's wrong and where, then aborts. In a release build
// (NDEBUG defined) the check isn't even compiled. Nothing from cord in here, so any file can include it.

namespace cord {

/** @brief Prints `file:line: [CORD] message` for the programmer, then aborts. Used by CORD_ASSERT. */
[[noreturn]] inline void failAssert(const std::source_location& where, const std::string& message) {
    std::cerr << where.file_name() << ":" << where.line() << ": [CORD] " << message << std::endl;
    std::abort();
}

} // namespace cord

// The message is only built when the condition fails, so it can be a string built on the fly.
#ifdef NDEBUG
#define CORD_ASSERT(condition, where, message) ((void)0)
#else
#define CORD_ASSERT(condition, where, message) ((condition) ? (void)0 : ::cord::failAssert((where), (message)))
#endif
