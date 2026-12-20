#include "cord.hpp"

#include <string>
#include <vector>

struct Config {
    std::vector<bool> value{};
};

void describe(cord::Struct<Config>& s) {
    s.add("value", &Config::value).each(cord::min(0));
}

int main() {
    return cord::parse<Config>("").hasErrors();
}
