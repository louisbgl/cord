#include "cord.hpp"

#include <string>
#include <vector>

struct Config {
    int value{};
};

void describe(cord::Struct<Config>& s) {
    s.add("value", &Config::value).min("a");
}

int main() {
    return cord::parse<Config>("").hasErrors();
}
