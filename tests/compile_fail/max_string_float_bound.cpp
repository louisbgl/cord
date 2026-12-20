#include "cord.hpp"

#include <string>
#include <vector>

struct Config {
    std::string value{};
};

void describe(cord::Struct<Config>& s) {
    s.add("value", &Config::value).max(2.5);
}

int main() {
    return cord::parse<Config>("").hasErrors();
}
