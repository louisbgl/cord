#include "cord.hpp"

struct Config {
    int port;
};

void describe(cord::Struct<Config>& s) {
    s.add("port", &Config::port).required().defaulted();
}

int main() {
    return cord::parse<Config>("").hasErrors();
}
