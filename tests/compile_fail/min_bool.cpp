#include "cord.hpp"

#include <string>
#include <vector>

struct Config {
    bool value{};
};

void describe(cord::Struct<Config>& s) {
    s.add("value", &Config::value).min(0);
}

int main() {
    return cord::parse<Config>("").hasErrors();
}
