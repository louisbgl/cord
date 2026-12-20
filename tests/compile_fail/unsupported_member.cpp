#include "cord.hpp"

#include <map>

struct Config {
    std::map<std::string, int> ports;
};

void describe(cord::Struct<Config>& s) {
    s.add("ports", &Config::ports);
}

int main() {
    return cord::parse<Config>("").hasErrors();
}
