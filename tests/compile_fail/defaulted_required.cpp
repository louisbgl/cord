#include "cord.hpp"

struct Config {
    int port;
};

void describe(cord::Struct<Config>& s) {
    s.add("port", &Config::port).defaulted().required();
}

int main() {
    return cord::parse<Config>("").hasErrors();
}
