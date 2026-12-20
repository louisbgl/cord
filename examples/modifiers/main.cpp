#include "cord.hpp"

#include <iostream>
#include <optional>
#include <string>
#include <vector>

// Modifiers: what you can chain on an add, to say more about a key than its type does
// Without any, an absent key is a warning and the member keeps its initializer
//
// Two kinds:
// - presence: required() and defaulted() decide what an absent key means
// - checks: min(), max(), oneOf(), each() and check() decide which values are accepted
// Checks run on a value that was read, and again before writing, so a saved file always reads back

struct Database {
    std::string host;
    int port = 5432;
};

struct Config {
    std::string name;
    int max_players = 16;
    std::string mode = "normal";
    std::vector<std::string> admins;
    std::optional<std::string> motd;
    Database database;
    std::optional<Database> replica;
};

void describe(cord::Struct<Database>& s) {
    s.add("host", &Database::host).required();

    // Absent, it's silent: 5432 is the usual port, leaving it out is normal, not worth a warning
    // required() and defaulted() together don't compile, they contradict each other
    // Checks chain with presence modifiers, in any order
    s.add("port", &Database::port).defaulted().min(1).max(65535);
}

void describe(cord::Struct<Config>& s) {
    // Absent, it's an error: there is no good default for a name
    // check() takes your own rule: return "" if the value is fine, else the error message
    s.add("name", &Config::name).required().check([](const std::string& name) {
        return name.find_first_not_of(' ') != std::string::npos ? "" : "Can't be blank";
    });

    // Absent, it's a warning: 16 is used
    // On a number, min() and max() bound the value itself
    s.add("max_players", &Config::max_players).min(1).max(64);

    // oneOf() works on strings and numbers. Choices of the wrong kind, like numbers here, don't compile
    s.add("mode", &Config::mode).oneOf({"easy", "normal", "hard"}).defaulted();

    // On a vector, max() bounds the number of elements, and each() runs a check on every element:
    // here, each name must be at least 3 characters long
    s.add("admins", &Config::admins).max(4).each(cord::min(3)).defaulted();

    // Absent, it's silent: the optional stays empty. It can't be required, that doesn't compile
    // A check on an optional applies to the value inside, when there is one
    s.add("motd", &Config::motd).max(80);

    // Careful, required() only speaks for its own key, not for the struct around it
    // Without this one, a config with no database at all would only be a warning,
    // even though Database requires a host
    s.add("database", &Config::database).required();

    // That's what makes this possible: no replica is fine, but a replica needs a host
    s.add("replica", &Config::replica);
}

void load(const std::string& path) {
    std::cout << path << ":\n";
    auto result = cord::parseFile<Config>(path);
    result.printDiagnostics(std::cout);

    Config config{};
    if (!result.get(config)) {
        std::cout << "Refused\n\n";
        return;
    }
    std::cout << "Loaded " << config.name << ", " << config.max_players << " players in " << config.mode
              << " mode, " << config.admins.size() << " admin(s), database on "
              << config.database.host << ":" << config.database.port
              << (config.replica ? ", with a replica" : ", no replica") << "\n\n";
}

int main() {
    load("examples/modifiers/server.cord");
    load("examples/modifiers/broken.cord"); // refused on purpose, to show the errors
    return 0;
}
