#include "cord.hpp"

#include <iostream>
#include <optional>

// Modifiers: what you can chain on an add, to say more about a key than its type does
// Without any, an absent key is a warning and the member keeps its initializer

struct Database {
    std::string host;
    int port = 5432;
};

struct Config {
    std::string name;
    int max_players = 16;
    std::optional<std::string> motd;
    Database database;
    std::optional<Database> replica;
};

void describe(cord::Struct<Database>& s) {
    s.add("host", &Database::host).required();

    // Absent, it's silent: 5432 is the usual port, leaving it out is normal, not worth a warning
    // required() and defaulted() together don't compile, they contradict each other
    s.add("port", &Database::port).defaulted();
}

void describe(cord::Struct<Config>& s) {
    // Absent, it's an error: there is no good default for a name
    s.add("name", &Config::name).required();

    // Absent, it's a warning: 16 is used
    s.add("max_players", &Config::max_players);

    // Absent, it's silent: the optional stays empty. It can't be required, that doesn't compile
    s.add("motd", &Config::motd);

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
    std::cout << "Loaded " << config.name << ", " << config.max_players << " players, database on "
              << config.database.host << ":" << config.database.port
              << (config.replica ? ", with a replica" : ", no replica") << "\n\n";
}

int main() {
    load("examples/modifiers/server.cord");
    load("examples/modifiers/broken.cord"); // refused on purpose, to show the errors
    return 0;
}
