#include "cord.hpp"

#include <string>
#include <vector>

struct Config {
    std::vector<int> value{};
};

void describe(cord::Struct<Config>& s) {
    s.add("value", &Config::value).oneOf({1, 2});
}

int main() {
    return cord::parse<Config>("").hasErrors();
}
