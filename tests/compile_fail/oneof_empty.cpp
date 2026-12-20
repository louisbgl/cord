#include "cord.hpp"

#include <string>

struct Config {
    std::string mode;
};

void describe(cord::Struct<Config>& s) {
    s.add("mode", &Config::mode).oneOf({});
}

int main() {
    return cord::parse<Config>("").hasErrors();
}
