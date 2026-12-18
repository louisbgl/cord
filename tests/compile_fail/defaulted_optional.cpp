#include "cord.hpp"

struct Config {
    std::optional<int> port;
};

void describe(cord::Struct<Config>& s) {
    s.add("port", &Config::port).defaulted();
}

int main() {
    return cord::parse<Config>("").hasErrors();
}
