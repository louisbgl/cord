// The key check is an assert: it only exists without NDEBUG, so make sure it's there.
#undef NDEBUG

#include "cord.hpp"
#include "quiet_abort.hpp"

struct Config {
    int a = 0;
    int b = 0;
};

void describe(cord::Struct<Config>& s) {
    s.add("port", &Config::a);
    s.add("max players", &Config::b);
}

int main() {
    return cord::parse<Config>("port = 1").hasErrors();
}
