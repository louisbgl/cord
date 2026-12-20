#pragma once

#include <csignal>
#include <cstdlib>

// A failed CORD_ASSERT calls abort(), which raises SIGABRT. Exiting from its handler ends the program
// normally with an error code, so the test doesn't show up in the system's crash reporter, and cord
// itself is unchanged. Installed before main() by this static initializer.
inline const bool quiet_abort = [] {
    std::signal(SIGABRT, [](int) { std::_Exit(3); });
    return true;
}();
