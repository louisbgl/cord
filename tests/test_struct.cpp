#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "context.hpp"
#include "parser.hpp"
#include "struct.hpp"
#include "test_helpers.hpp"

using cord::Context;
using cord::Converter;
using cord::Node;
using cord::Parser;
using cord::Struct;

namespace {

struct Pair {
    int a = 1;
    std::string b = "initial";
};

void describe(Struct<Pair>& s) {
    s.add("a", &Pair::a);
    s.add("b", &Pair::b);
}

struct Config {
    int port = 8080;
    int retries = 3;
    std::string name = "default";
    double ratio = 0.5;
    bool verbose = false;
};

void describe(Struct<Config>& s) {
    s.add("port", &Config::port);
    s.add("retries", &Config::retries);
    s.add("name", &Config::name);
    s.add("ratio", &Config::ratio);
    s.add("verbose", &Config::verbose);
}

struct Empty {};

void describe(Struct<Empty>&) {}

struct Pos {
    double x = 0.5;
    double y = 0.5;
};

void describe(Struct<Pos>& s) {
    s.add("x", &Pos::x);
    s.add("y", &Pos::y);
}

struct Optionals {
    std::optional<std::string> motd;
    std::optional<int> port;
    std::optional<int> workers = 4;
    std::optional<Pos> pos;
    int plain = 1;
};

void describe(Struct<Optionals>& s) {
    s.add("motd", &Optionals::motd);
    s.add("port", &Optionals::port);
    s.add("workers", &Optionals::workers);
    s.add("pos", &Optionals::pos);
    s.add("plain", &Optionals::plain);
}

struct Route {
    std::vector<Pos> points;
};

void describe(Struct<Route>& s) {
    s.add("points", &Route::points);
}

struct Player {
    std::string name = "nobody";
    Pos pos;
    int hp = 100;
};

void describe(Struct<Player>& s) {
    s.add("name", &Player::name);
    s.add("pos", &Player::pos);
    s.add("hp", &Player::hp);
}

struct World {
    Player player;
    Pos origin;
    Pos spawn;
};

void describe(Struct<World>& s) {
    s.add("player", &World::player);
    s.add("origin", &World::origin);
    s.add("spawn", &World::spawn);
}

struct Endpoint {
    std::string host = "localhost";
    int port = 80;
};

void describe(Struct<Endpoint>& s) {
    s.add("host", &Endpoint::host);
    s.add("port", &Endpoint::port).required();
}

struct Network {
    Endpoint main;
    Endpoint plain;
    std::optional<Endpoint> backup;
    std::vector<Endpoint> peers;
};

void describe(Struct<Network>& s) {
    s.add("main", &Network::main).required();
    s.add("plain", &Network::plain);
    s.add("backup", &Network::backup);
    s.add("peers", &Network::peers).required();
}

struct Tuning {
    int threads = 4;
    int retries = 3;
    Pos origin;
    std::vector<int> ports = {80};
};

void describe(Struct<Tuning>& s) {
    s.add("threads", &Tuning::threads).defaulted();
    s.add("retries", &Tuning::retries);
    s.add("origin", &Tuning::origin).defaulted();
    s.add("ports", &Tuning::ports).defaulted();
}

std::string positive(const int& value) {
    return value > 0 ? "" : "Must be positive";
}

std::string even(const int& value) {
    return value % 2 == 0 ? "" : "Must be even";
}

struct Checked {
    int port = 1;
    int workers = 2;
    int level = 0; // fails its own check, to tell when the check runs
    std::optional<int> timeout;
    std::string name = "x";
    std::vector<int> ports;
    Pos origin;
};

void describe(Struct<Pos>& s);

void describe(Struct<Checked>& s) {
    s.add("port", &Checked::port).check(positive);
    s.add("workers", &Checked::workers).check(positive).check(even).defaulted();
    s.add("level", &Checked::level).check(positive).defaulted();
    s.add("timeout", &Checked::timeout).check(positive);
    s.add("name", &Checked::name).required().check([](const std::string& name) { return name.empty() ? "Can't be empty" : ""; });
    s.add("ports", &Checked::ports).defaulted().check([](const std::vector<int>& ports) {
        return ports.size() <= 2 ? std::string{} : "At most 2, got " + std::to_string(ports.size());
    });
    s.add("origin", &Checked::origin).defaulted().check([](const Pos& pos) { return pos.x <= pos.y ? "" : "x must not be above y"; });
}

struct Bounded {
    int port = 80;
    unsigned workers = 1;
    double ratio = 1;
    std::optional<int> timeout;
    std::uint8_t level = 5;
    int custom = 10;
    std::string name = "default";
    std::optional<std::string> nick;
    std::vector<int> tags;
    std::optional<std::vector<std::string>> aliases;
    std::string initial = "x";
};

void describe(Struct<Bounded>& s) {
    s.add("port", &Bounded::port).min(1).defaulted();
    s.add("workers", &Bounded::workers).min(-1).defaulted();
    s.add("ratio", &Bounded::ratio).min(0.5).defaulted();
    s.add("timeout", &Bounded::timeout).min(3);
    s.add("level", &Bounded::level).min(2).defaulted();
    s.add("custom", &Bounded::custom).check(cord::min(5)).defaulted();
    s.add("name", &Bounded::name).min(3).defaulted();
    s.add("nick", &Bounded::nick).min(-1);
    s.add("tags", &Bounded::tags).min(2).defaulted();
    s.add("aliases", &Bounded::aliases).min(1);
    s.add("initial", &Bounded::initial).min(1).defaulted();
}

struct Capped {
    int port = 80;
    unsigned workers = 0;
    double ratio = 0.5;
    std::optional<int> timeout;
    std::uint8_t level = 1;
    int custom = 1;
    std::string name = "x";
    std::vector<int> tags;
    std::optional<std::vector<std::string>> aliases;
    std::string initial = "x";
    int both = 5;
};

void describe(Struct<Capped>& s) {
    s.add("port", &Capped::port).max(65535).defaulted();
    s.add("workers", &Capped::workers).max(-1).defaulted();
    s.add("ratio", &Capped::ratio).max(0.75).defaulted();
    s.add("timeout", &Capped::timeout).max(30);
    s.add("level", &Capped::level).max(9).defaulted();
    s.add("custom", &Capped::custom).check(cord::max(5)).defaulted();
    s.add("name", &Capped::name).max(4).defaulted();
    s.add("tags", &Capped::tags).max(2).defaulted();
    s.add("aliases", &Capped::aliases).max(0);
    s.add("initial", &Capped::initial).max(1).defaulted();
    s.add("both", &Capped::both).min(1).max(10).defaulted();
}

struct Chosen {
    std::string mode = "easy";
    int size = 8;
    unsigned id = 0;
    double ratio = 0.5;
    std::optional<std::string> theme;
    int custom = 1;
};

void describe(Struct<Chosen>& s) {
    s.add("mode", &Chosen::mode).oneOf({"easy", "normal", "hard"}).defaulted();
    s.add("size", &Chosen::size).oneOf({8, 16, 32}).defaulted();
    s.add("id", &Chosen::id).oneOf({-1, 0}).defaulted();
    s.add("ratio", &Chosen::ratio).oneOf({0.25, 0.5}).defaulted();
    s.add("theme", &Chosen::theme).oneOf({"dark", "light"});
    s.add("custom", &Chosen::custom).check(cord::oneOf({1, 2})).defaulted();
}

struct Lists {
    std::vector<int> tags;
    std::vector<std::vector<int>> grid;
    std::vector<std::vector<std::vector<int>>> cube;
    std::optional<std::vector<std::string>> names;
    std::vector<std::string> modes;
    std::vector<int> custom;
};

void describe(Struct<Lists>& s) {
    s.add("tags", &Lists::tags).each(cord::min(1)).defaulted();
    s.add("grid", &Lists::grid).each(cord::each(cord::min(0))).defaulted();
    s.add("cube", &Lists::cube).each(cord::each(cord::each(cord::min(0)))).defaulted();
    s.add("names", &Lists::names).each(cord::max(3));
    s.add("modes", &Lists::modes).each(cord::oneOf({"a", "b"})).max(2).defaulted();
    s.add("custom", &Lists::custom).check(cord::each([](const int& v) { return v % 2 == 0 ? "" : "Must be even"; })).defaulted();
}

struct Counted {
    int a = 0;
};

int counted_describes = 0;

void describe(Struct<Counted>& s) {
    counted_describes++;
    s.add("a", &Counted::a);
}

struct Undescribed {
    int a = 0;
};

template <class T>
struct Bound {
    T out{};
    bool ok = false;
    Context ctx;
};

/**
 * @brief Parses the source, then binds its tree to T through T's describe().
 */
template <class T>
Bound<T> bindSource(std::string_view source) {
    const cord::ParseResult parsed = Parser(source).parse();
    INFO(show(source));
    REQUIRE(parsed.diagnostics.empty());

    Struct<T> description;
    describe(description);

    Bound<T> bound;
    bound.ok = description.read(parsed.tree, bound.out, bound.ctx);
    return bound;
}

/**
 * @brief Sums up diagnostics as `error 1:5 port`, sorted: their order between keys is not part of the contract.
 */
std::vector<std::string> summary(const Context& ctx) {
    std::vector<std::string> lines;
    for (const cord::Diagnostic& diagnostic : ctx.diagnostics()) {
        lines.push_back((diagnostic.severity == cord::Severity::Error ? "error " : "warning ")
            + std::to_string(diagnostic.span.line) + ":" + std::to_string(diagnostic.span.column) + " " + diagnostic.path);
    }
    std::sort(lines.begin(), lines.end());
    return lines;
}

/**
 * @brief Prints diagnostics with their messages for a failure message.
 */
std::string trace(std::string_view source, const Context& ctx) {
    std::string text = "input: " + show(source) + "\ndiagnostics:";
    for (const cord::Diagnostic& diagnostic : ctx.diagnostics()) {
        text += "\n  " + std::to_string(diagnostic.span.line) + ":" + std::to_string(diagnostic.span.column)
              + " [" + diagnostic.path + "] " + diagnostic.message;
    }
    return text;
}

/** Whether add() accepts a member of type M. */
template <class T, class M>
concept CanAdd = requires(Struct<T>& s, M T::* field) { s.add("key", field); };

} // namespace

// Macros, not functions: a failure must point at the test's line, not at a helper's.

/** Binds the source: read returned `expected_ok`, and these are all the diagnostics. Leaves `bound` to check. */
#define BIND(T, source, expected_ok, ...)                                   \
    const Bound<T> bound = bindSource<T>(source);                                 \
    INFO(trace(source, bound.ctx));                                         \
    CHECK(bound.ok == (expected_ok));                                       \
    CHECK(summary(bound.ctx) == std::vector<std::string>{__VA_ARGS__})

TEST_CASE("Keys and member types", "[struct]") {
    STATIC_CHECK(CanAdd<Pair, int>);
    STATIC_CHECK(CanAdd<Pair, std::string>);
    STATIC_CHECK(CanAdd<Pair, double>);
    STATIC_CHECK(CanAdd<Pair, bool>);
}

TEST_CASE("Present keys", "[struct][present]") {
    SECTION("each value goes to its own member") {
        BIND(Config, "port = 1\nretries = 2\nname = \"x\"\nratio = 2.5\nverbose = true", true);
        CHECK(bound.out.port == 1);
        CHECK(bound.out.retries == 2);
        CHECK(bound.out.name == "x");
        CHECK(bound.out.ratio == 2.5);
        CHECK(bound.out.verbose == true);
    }
    SECTION("the order in the config does not matter") {
        BIND(Pair, "b = \"y\"\na = 2", true);
        CHECK(bound.out.a == 2);
        CHECK(bound.out.b == "y");
    }
    SECTION("each member's converter is used") {
        BIND(Config, "port = 1\nretries = 2\nname = \"x\"\nratio = 1\nverbose = true", true);
        CHECK(bound.out.ratio == 1.0);
    }
}

TEST_CASE("Absent keys", "[struct][absent]") {
    SECTION("warn with no position, and keep the initializer") {
        BIND(Pair, "a = 2", true, "warning 0:0 b");
        CHECK(bound.out.a == 2);
        CHECK(bound.out.b == "initial");
    }
    SECTION("each one warns") {
        BIND(Pair, "", true, "warning 0:0 a", "warning 0:0 b");
        CHECK(bound.out.a == 1);
        CHECK(bound.out.b == "initial");
    }
    SECTION("keys are case sensitive") {
        BIND(Pair, "A = 2\nb = \"y\"", true, "warning 0:0 a", "warning 1:1 A");
        CHECK(bound.out.a == 1);
    }
}

TEST_CASE("Unknown keys", "[struct][unknown]") {
    SECTION("warn at their key, and change nothing") {
        BIND(Pair, "a = 2\nb = \"y\"\nc = 3", true, "warning 3:1 c");
        CHECK(bound.out.a == 2);
        CHECK(bound.out.b == "y");
    }
    SECTION("any value is fine, nothing converts it") {
        BIND(Pair, "a = 2\nb = \"y\"\nc = [1, \"two\"]\nd = { e = 1 }", true, "warning 3:1 c", "warning 4:1 d");
    }
    SECTION("repeated, each one warns as unknown") {
        BIND(Pair, "a = 2\nb = \"y\"\nc = 1\nc = 2", true, "warning 3:1 c", "warning 4:1 c");
    }
    SECTION("a struct with no keys") {
        BIND(Empty, "a = 1", true, "warning 1:1 a");
    }
}

TEST_CASE("Duplicate keys", "[struct][duplicate]") {
    SECTION("the last one wins, and the repeat warns") {
        BIND(Pair, "a = 2\na = 3\nb = \"y\"", true, "warning 2:1 a");
        CHECK(bound.out.a == 3);
    }
    SECTION("each repeat warns") {
        BIND(Pair, "a = 2\na = 3\na = 4\nb = \"y\"", true, "warning 2:1 a", "warning 3:1 a");
        CHECK(bound.out.a == 4);
    }
    SECTION("an overridden value is never converted") {
        BIND(Pair, "a = \"not an int\"\na = 3\nb = \"y\"", true, "warning 2:1 a");
        CHECK(bound.out.a == 3);
    }
    SECTION("a bad last value is an error, even after a good one") {
        BIND(Pair, "a = 2\na = \"not an int\"\nb = \"y\"", false, "error 2:5 a", "warning 2:1 a");
    }
}

TEST_CASE("Bad values", "[struct][bad]") {
    SECTION("fail the read, with the key as the path") {
        BIND(Pair, "a = \"not an int\"\nb = \"y\"", false, "error 1:5 a");
    }
    SECTION("the other keys are still read") {
        BIND(Pair, "a = \"not an int\"\nb = \"y\"", false, "error 1:5 a");
        CHECK(bound.out.b == "y");
    }
    SECTION("each one is reported") {
        BIND(Pair, "a = \"not an int\"\nb = 2", false, "error 1:5 a", "error 2:5 b");
    }
    SECTION("warnings are reported along with errors") {
        BIND(Pair, "a = \"not an int\"\nc = 1", false, "error 1:5 a", "warning 0:0 b", "warning 2:1 c");
    }
}

TEST_CASE("Which structs can be converted", "[struct][nested]") {
    STATIC_CHECK(cord::Convertible<Pos>);
    STATIC_CHECK(cord::Convertible<Player>);
    STATIC_CHECK(CanAdd<World, Player>);
    STATIC_CHECK_FALSE(cord::Convertible<Undescribed>);
    STATIC_CHECK_FALSE(cord::Describable<int>);
    STATIC_CHECK_FALSE(cord::Describable<double>);
    STATIC_CHECK_FALSE(cord::Describable<Undescribed>);
}

TEST_CASE("Nested structs", "[struct][nested]") {
    SECTION("values reach the inner members") {
        BIND(Player, "name = \"bob\"\npos = { x = 1.5, y = 2.5 }\nhp = 5", true);
        CHECK(bound.out.name == "bob");
        CHECK(bound.out.pos.x == 1.5);
        CHECK(bound.out.pos.y == 2.5);
        CHECK(bound.out.hp == 5);
    }
    SECTION("over several lines") {
        BIND(Player, "name = \"bob\"\npos = {\n  x = 1.5,\n  y = 2.5,\n}\nhp = 5", true);
        CHECK(bound.out.pos.y == 2.5);
    }
    SECTION("several levels") {
        BIND(World, "player = { name = \"bob\", pos = { x = 1.5, y = 2.5 }, hp = 5 }\n"
                    "origin = { x = 3.5, y = 4.5 }\nspawn = { x = 5.5, y = 6.5 }", true);
        CHECK(bound.out.player.name == "bob");
        CHECK(bound.out.player.pos.y == 2.5);
    }
    SECTION("two members of the same struct type stay separate") {
        BIND(World, "player = { name = \"bob\", pos = { x = 1.5, y = 2.5 }, hp = 5 }\n"
                    "origin = { x = 3.5, y = 4.5 }\nspawn = { x = 5.5, y = 6.5 }", true);
        CHECK(bound.out.origin.x == 3.5);
        CHECK(bound.out.spawn.x == 5.5);
    }
}

TEST_CASE("Nested structs report like the top level", "[struct][nested]") {
    SECTION("a bad value has the full path") {
        BIND(Player, "name = \"bob\"\npos = { x = \"oops\", y = 2.5 }\nhp = 5", false, "error 2:13 pos.x");
    }
    SECTION("through several levels") {
        BIND(World, "player = { name = \"bob\", pos = { x = 1.5, y = true }, hp = 5 }\n"
                    "origin = { x = 3.5, y = 4.5 }\nspawn = { x = 5.5, y = 6.5 }", false, "error 1:47 player.pos.y");
    }
    SECTION("the other values are still read") {
        BIND(Player, "name = \"bob\"\npos = { x = \"oops\", y = 2.5 }\nhp = 5", false, "error 2:13 pos.x");
        CHECK(bound.out.pos.y == 2.5);
        CHECK(bound.out.hp == 5);
    }
    SECTION("an absent inner key warns, and keeps its initializer") {
        BIND(Player, "name = \"bob\"\npos = { x = 1.5 }\nhp = 5", true, "warning 0:0 pos.y");
        CHECK(bound.out.pos.x == 1.5);
        CHECK(bound.out.pos.y == 0.5);
    }
    SECTION("an absent object warns once, not once per inner key") {
        BIND(Player, "name = \"bob\"\nhp = 5", true, "warning 0:0 pos");
        CHECK(bound.out.pos.x == 0.5);
    }
    SECTION("an unknown inner key warns") {
        BIND(Player, "name = \"bob\"\npos = { x = 1.5, y = 2.5, z = 3.5 }\nhp = 5", true, "warning 2:27 pos.z");
    }
    SECTION("a duplicate inner key warns, and the last one wins") {
        BIND(Player, "name = \"bob\"\npos = { x = 1.5, x = 2.5, y = 3.5 }\nhp = 5", true, "warning 2:18 pos.x");
        CHECK(bound.out.pos.x == 2.5);
    }
    SECTION("an empty object warns for each key") {
        BIND(Player, "name = \"bob\"\npos = {}\nhp = 5", true, "warning 0:0 pos.x", "warning 0:0 pos.y");
    }
}

TEST_CASE("A struct member needs an object", "[struct][nested]") {
    SECTION("anything else is refused at the value") {
        BIND(Player, "name = \"bob\"\npos = 1\nhp = 5", false, "error 2:7 pos");
    }
    SECTION("an array is not an object") {
        BIND(Player, "name = \"bob\"\npos = [1.5, 2.5]\nhp = 5", false, "error 2:7 pos");
    }
    SECTION("nothing inside it gets reported") {
        BIND(Player, "name = \"bob\"\npos = \"nope\"\nhp = 5", false, "error 2:7 pos");
        CHECK(bound.out.hp == 5);
    }
}

TEST_CASE("Vectors of structs", "[struct][nested][vector]") {
    SECTION("each element is read as a struct") {
        BIND(Route, "points = [{ x = 1.5, y = 2.5 }, { x = 3.5, y = 4.5 }]", true);
        REQUIRE(bound.out.points.size() == 2);
        CHECK(bound.out.points[0].y == 2.5);
        CHECK(bound.out.points[1].x == 3.5);
    }
    SECTION("an empty array") {
        BIND(Route, "points = []", true);
        CHECK(bound.out.points.empty());
    }
    SECTION("a bad inner value has the index in its path") {
        BIND(Route, "points = [{ x = 1.5, y = 2.5 }, { x = \"oops\", y = 1.5 }]", false, "error 1:39 points[1].x");
    }
    SECTION("an absent inner key warns with the index in its path") {
        BIND(Route, "points = [{ x = 1.5 }]", true, "warning 0:0 points[0].y");
        REQUIRE(bound.out.points.size() == 1);
        CHECK(bound.out.points[0].y == 0.5);
    }
    SECTION("an unknown inner key warns with the index in its path") {
        BIND(Route, "points = [{ x = 1.5, y = 2.5, z = 1 }]", true, "warning 1:31 points[0].z");
    }
    SECTION("an element that is not an object") {
        BIND(Route, "points = [1]", false, "error 1:11 points[0]");
    }
}

TEST_CASE("Optional members", "[struct][optional]") {
    SECTION("absent, they stay silent and empty") {
        BIND(Optionals, "plain = 2", true);
        CHECK_FALSE(bound.out.motd.has_value());
        CHECK_FALSE(bound.out.port.has_value());
        CHECK_FALSE(bound.out.pos.has_value());
    }
    SECTION("absent, an initializer is kept like for any member") {
        BIND(Optionals, "plain = 2", true);
        CHECK(bound.out.workers == 4);
    }
    SECTION("only plain members warn when absent") {
        BIND(Optionals, "", true, "warning 0:0 plain");
    }
    SECTION("present, they hold the value") {
        BIND(Optionals, "motd = \"hi\"\nport = 80\nworkers = 8\npos = { x = 1.5, y = 2.5 }\nplain = 2", true);
        CHECK(bound.out.motd == "hi");
        CHECK(bound.out.port == 80);
        CHECK(bound.out.workers == 8);
        REQUIRE(bound.out.pos.has_value());
        CHECK(bound.out.pos->y == 2.5);
    }
    SECTION("a bad value is an error") {
        BIND(Optionals, "port = \"80\"\nplain = 2", false, "error 1:8 port");
    }
    SECTION("unknown and duplicate keys still warn") {
        BIND(Optionals, "port = 80\nport = 81\nplain = 2\nextra = 1", true, "warning 2:1 port", "warning 4:1 extra");
        CHECK(bound.out.port == 81);
    }
    SECTION("an optional struct follows the struct rules inside") {
        BIND(Optionals, "pos = { x = \"oops\", y = 2.5 }\nplain = 2", false, "error 1:13 pos.x");
    }
    SECTION("an absent key inside an optional struct still warns") {
        BIND(Optionals, "pos = { x = 1.5 }\nplain = 2", true, "warning 0:0 pos.y");
        REQUIRE(bound.out.pos.has_value());
        CHECK(bound.out.pos->y == 0.5);
    }
}

TEST_CASE("Required members", "[struct][required]") {
    SECTION("present, they are read like any member") {
        BIND(Endpoint, "host = \"x\"\nport = 1", true);
        CHECK(bound.out.port == 1);
    }
    SECTION("absent, they are an error with no position") {
        BIND(Endpoint, "host = \"x\"", false, "error 0:0 port");
    }
    SECTION("absent, the other keys are still read and reported") {
        BIND(Endpoint, "extra = 1", false, "error 0:0 port", "warning 0:0 host", "warning 1:1 extra");
    }
    SECTION("a bad value is reported once, as a bad value") {
        BIND(Endpoint, "host = \"x\"\nport = true", false, "error 2:8 port");
    }
    SECTION("an empty array is present") {
        BIND(Network, "main = { host = \"x\", port = 1 }\nplain = { host = \"x\", port = 1 }\npeers = []", true);
        CHECK(bound.out.peers.empty());
    }
}

TEST_CASE("Defaulted members", "[struct][defaulted]") {
    SECTION("absent, they are silent and keep their initializer") {
        BIND(Tuning, "retries = 5", true);
        CHECK(bound.out.threads == 4);
        CHECK(bound.out.ports == std::vector<int>{80});
    }
    SECTION("only plain members still warn") {
        BIND(Tuning, "", true, "warning 0:0 retries");
    }
    SECTION("present, they are read like any member") {
        BIND(Tuning, "threads = 8\nretries = 5\nports = []", true);
        CHECK(bound.out.threads == 8);
        CHECK(bound.out.ports.empty());
    }
    SECTION("a bad value is still an error") {
        BIND(Tuning, "threads = \"x\"\nretries = 5", false, "error 1:11 threads");
    }
    SECTION("an absent defaulted struct is silent, nothing inside it is looked for") {
        BIND(Tuning, "retries = 5", true);
        CHECK(bound.out.origin.x == 0.5);
    }
    SECTION("inside a present struct, its own keys still warn") {
        BIND(Tuning, "retries = 5\norigin = { x = 1 }", true, "warning 0:0 origin.y");
    }
}

TEST_CASE("Checks", "[struct][check]") {
    SECTION("a value that passes is read like any other") {
        BIND(Checked, "port = 3\nname = \"a\"\ntimeout = 5\nports = [1, 2]", true);
        CHECK(bound.out.port == 3);
        CHECK(bound.out.timeout == 5);
    }
    SECTION("a value that fails is an error at the value, with the check's message") {
        BIND(Checked, "port = 0\nname = \"a\"", false, "error 1:8 port");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be positive");
    }
    SECTION("each failing check is reported, in order, and the other keys are still read") {
        BIND(Checked, "port = 1\nname = \"a\"\nworkers = -3", false, "error 3:11 workers", "error 3:11 workers");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be positive");
        CHECK(bound.ctx.diagnostics()[1].message == "Must be even");
    }
    SECTION("they don't run on a value that could not be read") {
        BIND(Checked, "port = 1\nname = \"a\"\nlevel = \"x\"", false, "error 3:9 level");
        CHECK(bound.ctx.diagnostics()[0].message == "Expected an integer");
    }
    SECTION("they don't run on an absent key: the initializer is kept as it is") {
        BIND(Checked, "name = \"a\"", true, "warning 0:0 port");
        CHECK(bound.out.level == 0);
    }
    SECTION("an optional is checked on its value, only when it is present") {
        BIND(Checked, "port = 1\nname = \"a\"\ntimeout = -1", false, "error 3:11 timeout");
    }
    SECTION("they work with any member type: string, vector, struct") {
        BIND(Checked, "port = 1\nname = \"\"\nports = [1, 2, 3]\norigin = { x = 2, y = 1 }", false,
            "error 2:8 name", "error 3:9 ports", "error 4:10 origin");
        CHECK(bound.ctx.diagnostics()[1].message == "At most 2, got 3");
    }
    SECTION("a check chains with presence modifiers, before or after them") {
        BIND(Checked, "port = 1", false, "error 0:0 name");
    }
}

TEST_CASE("min() on numbers", "[struct][check][min]") {
    SECTION("the bound itself passes") {
        BIND(Bounded, "port = 1\nratio = 0.5\ntimeout = 3\nlevel = 2\ncustom = 5", true);
    }
    SECTION("below the bound is an error, with both values in the message") {
        BIND(Bounded, "port = 0", false, "error 1:8 port");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be at least 1, got 0");
    }
    SECTION("a float bound prints as written") {
        BIND(Bounded, "ratio = 0.25", false, "error 1:9 ratio");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be at least 0.5, got 0.25");
    }
    SECTION("a negative bound on an unsigned member compares as numbers, not as bits") {
        BIND(Bounded, "workers = 0", true);
    }
    SECTION("a small integer type prints as a number, not as a character") {
        BIND(Bounded, "level = 1", false, "error 1:9 level");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be at least 2, got 1");
    }
    SECTION("an optional is checked on its value") {
        BIND(Bounded, "timeout = 2", false, "error 1:11 timeout");
    }
    SECTION("cord::min() is the same check, for check()") {
        BIND(Bounded, "custom = 4", false, "error 1:10 custom");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be at least 5, got 4");
    }
}

TEST_CASE("min() on strings", "[struct][check][min]") {
    SECTION("bounds the length") {
        BIND(Bounded, "name = \"abc\"", true);
    }
    SECTION("too short is an error, with both lengths in the message") {
        BIND(Bounded, "name = \"ab\"", false, "error 1:8 name");
        CHECK(bound.ctx.diagnostics()[0].message == "Must have at least 3 characters, got 2");
    }
    SECTION("an empty string has length 0") {
        BIND(Bounded, "name = \"\"", false, "error 1:8 name");
        CHECK(bound.ctx.diagnostics()[0].message == "Must have at least 3 characters, got 0");
    }
    SECTION("the length is counted in bytes") {
        BIND(Bounded, "name = \"\u00e9a\"", true); // é is 2 bytes
    }
    SECTION("a negative bound passes any length, it doesn't wrap around") {
        BIND(Bounded, "nick = \"\"", true);
    }
}

TEST_CASE("min() on vectors", "[struct][check][min]") {
    SECTION("bounds the number of elements") {
        BIND(Bounded, "tags = [1, 2]", true);
    }
    SECTION("too few is an error, with both counts in the message") {
        BIND(Bounded, "tags = [1]", false, "error 1:8 tags");
        CHECK(bound.ctx.diagnostics()[0].message == "Must have at least 2 elements, got 1");
    }
    SECTION("an optional vector is checked on its value") {
        BIND(Bounded, "aliases = []", false, "error 1:11 aliases");
        CHECK(bound.ctx.diagnostics()[0].message == "Must have at least 1 element, got 0");
    }
}

TEST_CASE("min() messages read as English", "[struct][check][min]") {
    SECTION("a count of one is singular") {
        BIND(Bounded, "initial = \"\"", false, "error 1:11 initial");
        CHECK(bound.ctx.diagnostics()[0].message == "Must have at least 1 character, got 0");
    }
}

TEST_CASE("max() on numbers", "[struct][check][max]") {
    SECTION("the bound itself passes") {
        BIND(Capped, "port = 65535\nratio = 0.75\ntimeout = 30\nlevel = 9\ncustom = 5", true);
    }
    SECTION("above the bound is an error, with both values in the message") {
        BIND(Capped, "port = 70000", false, "error 1:8 port");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be at most 65535, got 70000");
    }
    SECTION("a float bound prints as written") {
        BIND(Capped, "ratio = 0.8", false, "error 1:9 ratio");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be at most 0.75, got 0.8");
    }
    SECTION("a negative bound on an unsigned member compares as numbers, not as bits") {
        BIND(Capped, "workers = 0", false, "error 1:11 workers");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be at most -1, got 0");
    }
    SECTION("a small integer type prints as a number, not as a character") {
        BIND(Capped, "level = 10", false, "error 1:9 level");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be at most 9, got 10");
    }
    SECTION("an optional is checked on its value") {
        BIND(Capped, "timeout = 31", false, "error 1:11 timeout");
    }
    SECTION("cord::max() is the same check, for check()") {
        BIND(Capped, "custom = 6", false, "error 1:10 custom");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be at most 5, got 6");
    }
}

TEST_CASE("max() on strings and vectors", "[struct][check][max]") {
    SECTION("the bound itself passes") {
        BIND(Capped, "name = \"abcd\"\ntags = [1, 2]\naliases = []", true);
    }
    SECTION("a string too long is an error, with both lengths in the message") {
        BIND(Capped, "name = \"abcde\"", false, "error 1:8 name");
        CHECK(bound.ctx.diagnostics()[0].message == "Must have at most 4 characters, got 5");
    }
    SECTION("the length is counted in bytes") {
        BIND(Capped, "name = \"\u00e9\u00e9\u00e9\"", false, "error 1:8 name"); // 3 characters, 6 bytes
        CHECK(bound.ctx.diagnostics()[0].message == "Must have at most 4 characters, got 6");
    }
    SECTION("a vector with too many elements is an error") {
        BIND(Capped, "tags = [1, 2, 3]", false, "error 1:8 tags");
        CHECK(bound.ctx.diagnostics()[0].message == "Must have at most 2 elements, got 3");
    }
    SECTION("an optional vector is checked on its value") {
        BIND(Capped, "aliases = [\"a\"]", false, "error 1:11 aliases");
        CHECK(bound.ctx.diagnostics()[0].message == "Must have at most 0 elements, got 1");
    }
    SECTION("a count of one is singular") {
        BIND(Capped, "initial = \"ab\"", false, "error 1:11 initial");
        CHECK(bound.ctx.diagnostics()[0].message == "Must have at most 1 character, got 2");
    }
}

TEST_CASE("min() and max() together", "[struct][check][min][max]") {
    SECTION("inside the range passes") {
        BIND(Capped, "both = 10", true);
    }
    SECTION("each side reports its own bound") {
        BIND(Capped, "both = 0", false, "error 1:8 both");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be at least 1, got 0");
    }
    SECTION("the other side") {
        BIND(Capped, "both = 11", false, "error 1:8 both");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be at most 10, got 11");
    }
}

TEST_CASE("oneOf()", "[struct][check][oneOf]") {
    SECTION("each choice passes") {
        BIND(Chosen, "mode = \"hard\"\nsize = 32\nratio = 0.25\ntheme = \"light\"\ncustom = 2", true);
    }
    SECTION("a string that isn't a choice is an error, listing the choices in quotes") {
        BIND(Chosen, "mode = \"expert\"", false, "error 1:8 mode");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be one of \"easy\", \"normal\", \"hard\", got \"expert\"");
    }
    SECTION("strings compare exactly, case included") {
        BIND(Chosen, "mode = \"Easy\"", false, "error 1:8 mode");
    }
    SECTION("a number that isn't a choice is an error, numbers without quotes") {
        BIND(Chosen, "size = 10", false, "error 1:8 size");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be one of 8, 16, 32, got 10");
    }
    SECTION("a float choice is matched by the same number written in the config") {
        BIND(Chosen, "ratio = 0.5", true);
    }
    SECTION("a negative choice never matches an unsigned value by wrapping around") {
        BIND(Chosen, "id = 4294967295", false, "error 1:6 id");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be one of -1, 0, got 4294967295");
    }
    SECTION("an optional is checked on its value") {
        BIND(Chosen, "theme = \"blue\"", false, "error 1:9 theme");
    }
    SECTION("cord::oneOf() is the same check, for check()") {
        BIND(Chosen, "custom = 3", false, "error 1:10 custom");
        CHECK(bound.ctx.diagnostics()[0].message == "Must be one of 1, 2, got 3");
    }
}

TEST_CASE("each()", "[struct][check][each]") {
    SECTION("passes when every element passes, and an empty vector always does") {
        BIND(Lists, "tags = [1, 2]\ngrid = [[0], [], [1, 2]]\ncube = []\nnames = [\"ab\"]\nmodes = [\"a\"]", true);
    }
    SECTION("every failing element is reported in one error, after its index") {
        BIND(Lists, "tags = [1, 0, 5, -2]", false, "error 1:8 tags");
        CHECK(bound.ctx.diagnostics()[0].message == "[1] Must be at least 1, got 0; [3] Must be at least 1, got -2");
    }
    SECTION("nested, each failure has its full index") {
        BIND(Lists, "grid = [[0, -1], [2], [-3, -4]]", false, "error 1:8 grid");
        CHECK(bound.ctx.diagnostics()[0].message
            == "[0][1] Must be at least 0, got -1; [2][0] Must be at least 0, got -3; [2][1] Must be at least 0, got -4");
    }
    SECTION("nested three times") {
        BIND(Lists, "cube = [[[0, -1], [2]], [[3], [-4, -5]]]", false, "error 1:8 cube");
        CHECK(bound.ctx.diagnostics()[0].message
            == "[0][0][1] Must be at least 0, got -1; [1][1][0] Must be at least 0, got -4; [1][1][1] Must be at least 0, got -5");
    }
    SECTION("on an optional vector, only when it is present") {
        BIND(Lists, "names = [\"abcd\", \"x\"]", false, "error 1:9 names");
        CHECK(bound.ctx.diagnostics()[0].message == "[0] Must have at most 3 characters, got 4");
    }
    SECTION("takes any check, and chains with checks on the vector itself") {
        BIND(Lists, "modes = [\"a\", \"c\", \"d\"]", false, "error 1:9 modes", "error 1:9 modes");
        CHECK(bound.ctx.diagnostics()[0].message == "[1] Must be one of \"a\", \"b\", got \"c\"; [2] Must be one of \"a\", \"b\", got \"d\"");
        CHECK(bound.ctx.diagnostics()[1].message == "Must have at most 2 elements, got 3");
    }
    SECTION("cord::each() takes your own checks too") {
        BIND(Lists, "custom = [2, 3]", false, "error 1:10 custom");
        CHECK(bound.ctx.diagnostics()[0].message == "[1] Must be even");
    }
}

TEST_CASE("Required members inside other members", "[struct][required][nested]") {
    const std::string main = "main = { host = \"x\", port = 1 }\n";
    const std::string plain = "plain = { host = \"x\", port = 1 }\n";

    SECTION("each missing one has its full path") {
        BIND(Network, plain + "main = { host = \"x\" }\npeers = [{ host = \"x\", port = 1 }, { host = \"x\" }]", false,
            "error 0:0 main.port", "error 0:0 peers[1].port");
    }
    SECTION("an absent plain parent only warns, its required key is never looked for") {
        BIND(Network, main + "peers = []", true, "warning 0:0 plain");
        CHECK(bound.out.plain.port == 80);
    }
    SECTION("an absent required parent is the only error, not what is inside") {
        BIND(Network, plain + "peers = []", false, "error 0:0 main");
    }
    SECTION("an optional parent may be absent, but not incomplete") {
        BIND(Network, main + plain + "peers = []\nbackup = { host = \"x\" }", false, "error 0:0 backup.port");
    }
}

TEST_CASE("describe() runs once per type", "[struct][nested]") {
    const cord::ParseResult parsed = Parser("a = 1").parse();
    REQUIRE(parsed.tree.size() == 1);
    const Node& node = parsed.tree[0].value;

    const cord::ParseResult object = Parser("o = { a = 1 }").parse();
    REQUIRE(object.tree.size() == 1);

    Context ctx;
    Counted out;
    CHECK(Converter<Counted>::read(object.tree[0].value, out, ctx));
    CHECK(Converter<Counted>::read(object.tree[0].value, out, ctx));
    CHECK_FALSE(Converter<Counted>::read(node, out, ctx));
    CHECK(out.a == 1);
    CHECK(counted_describes == 1);
}

TEST_CASE("Paths", "[struct][path]") {
    const cord::ParseResult parsed = Parser("a = \"not an int\"\nc = 1\nc = 2").parse();
    REQUIRE(parsed.diagnostics.empty());
    Struct<Pair> description;
    describe(description);

    Pair out;
    Context ctx;
    ctx.pushKey("server");
    CHECK_FALSE(description.read(parsed.tree, out, ctx));

    SECTION("keys nest under the path already entered") {
        for (const cord::Diagnostic& diagnostic : ctx.diagnostics()) {
            INFO(diagnostic.message);
            CHECK(diagnostic.path.starts_with("server."));
        }
        CHECK(ctx.diagnostics().size() == 4);
    }
    SECTION("the path is left as it was found") {
        CHECK(ctx.path() == "server");
    }
    SECTION("every diagnostic explains itself") {
        for (const cord::Diagnostic& diagnostic : ctx.diagnostics()) {
            INFO(diagnostic.path);
            CHECK_FALSE(diagnostic.message.empty());
        }
    }
}
