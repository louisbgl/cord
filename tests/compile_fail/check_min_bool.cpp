#include "cord.hpp"

#include <string>
#include <vector>

struct Config {
    bool value{};
};

void describe(cord::Struct<Config>& s) {
    s.add("value", &Config::value).check(cord::min(0));
}

int main() {
    return cord::parse<Config>("").hasErrors();
}
