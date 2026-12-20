#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "cord.hpp"
#include "test_helpers.hpp"

namespace {

struct Pos {
    float x = 0;
    float y = 0;
    bool operator==(const Pos&) const = default;
};

struct Entity {
    std::string name;
    Pos pos;
    int hp = 100;
    std::optional<int> armor;
    bool operator==(const Entity&) const = default;
};

struct Game {
    std::string name = "cord";
    unsigned port = 8080;
    double ratio = 0;
    bool verbose = false;
    std::vector<std::string> tags;
    std::vector<std::vector<int>> grid;
    std::vector<Entity> entities;
    std::optional<std::string> motd;
    bool operator==(const Game&) const = default;
};

void describe(cord::Struct<Pos>& s) {
    s.add("x", &Pos::x);
    s.add("y", &Pos::y);
}

void describe(cord::Struct<Entity>& s) {
    s.add("name", &Entity::name);
    s.add("pos", &Entity::pos);
    s.add("hp", &Entity::hp);
    s.add("armor", &Entity::armor);
}

void describe(cord::Struct<Game>& s) {
    s.add("name", &Game::name);
    s.add("port", &Game::port);
    s.add("ratio", &Game::ratio);
    s.add("verbose", &Game::verbose);
    s.add("tags", &Game::tags);
    s.add("grid", &Game::grid);
    s.add("entities", &Game::entities);
    s.add("motd", &Game::motd);
}

Game sampleGame() {
    Game game;
    game.name = "a \"quoted\"\tname\n";
    game.port = 1;
    game.ratio = -0.75;
    game.verbose = true;
    game.tags = {"fast", "small"};
    game.grid = {{1, 2}, {3, 4}};
    game.entities = {
        {.name = "a", .pos = {1.5f, -2.0f}, .hp = 10, .armor = 5},
        {.name = "b", .pos = {0.1f, 3.0f}, .hp = 20, .armor = std::nullopt},
    };
    game.motd = "hi";
    return game;
}

template <class T>
struct Numbers {
    T value{};
    bool operator==(const Numbers&) const = default;
};

template <class T>
void describe(cord::Struct<Numbers<T>>& s) {
    s.add("value", &Numbers<T>::value);
}

struct Holes {
    std::vector<std::optional<int>> values;
};

void describe(cord::Struct<Holes>& s) {
    s.add("values", &Holes::values);
}

/** Prints a write result for a failure message. */
struct Limits {
    int port = 80;
    std::optional<int> timeout;
};

void describe(cord::Struct<Limits>& s) {
    const auto positive = [](const int& value) { return value > 0 ? "" : "Must be positive"; };
    const auto small = [](const int& value) { return value < 1000 ? "" : "Must be under 1000"; };
    s.add("port", &Limits::port).check(positive).check(small);
    s.add("timeout", &Limits::timeout).check(positive);
}

struct Tagged {
    std::vector<int> tags;
};

void describe(cord::Struct<Tagged>& s) {
    s.add("tags", &Tagged::tags).each(cord::min(1));
}

std::string trace(const cord::Result<std::string>& result) {
    std::string text = "text: " + (result.value ? show(*result.value) : std::string("empty")) + "\ndiagnostics:";
    for (const cord::Diagnostic& diagnostic : result.diagnostics) text += "\n  " + cord::toString(diagnostic);
    return text;
}

/** Writes value, then parses the text back. */
template <class T>
cord::Result<T> roundTrip(const T& value) {
    const cord::Result<std::string> written = cord::write(value);
    INFO(trace(written));
    REQUIRE(written.value.has_value());
    return cord::parse<T>(*written.value);
}

std::string printTree(std::string_view source) {
    const cord::ParseResult parsed = cord::Parser(source).parse();
    INFO("input: " << show(source));
    REQUIRE(parsed.diagnostics.empty());
    return cord::Printer(parsed.tree).print();
}

std::string readFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

/** A fresh directory under the system temp dir, removed with the object. */
struct TempDir {
    std::filesystem::path path = std::filesystem::temp_directory_path() / "cord_test_write";
    TempDir() {
        std::filesystem::remove_all(path);
        std::filesystem::create_directories(path);
    }
    ~TempDir() { std::filesystem::remove_all(path); }
};

} // namespace

TEST_CASE("The printer lays out a tree", "[write][printer]") {
    SECTION("one top-level entry per line") {
        CHECK(printTree("a = 1\nb = true\nc = \"x\"") == "a = 1\nb = true\nc = \"x\"\n");
    }
    SECTION("an empty tree prints nothing") {
        CHECK(printTree("") == "");
    }
    SECTION("flat arrays and objects stay on one line, without the trailing comma") {
        CHECK(printTree("a = [1, 2,]\nb = { x = 1.5, y = -2.0 }") == "a = [1, 2]\nb = { x = 1.5, y = -2.0 }\n");
    }
    SECTION("empty arrays and objects") {
        CHECK(printTree("a = []\nb = {}") == "a = []\nb = {}\n");
    }
    SECTION("nested containers open one element per line") {
        CHECK(printTree("grid = [[1, 2], [3, 4]]") == "grid = [\n    [1, 2],\n    [3, 4],\n]\n");
        CHECK(printTree("p = { name = \"bob\", pos = { x = 1 } }")
            == "p = {\n    name = \"bob\",\n    pos = { x = 1 },\n}\n");
    }
    SECTION("indentation follows the depth") {
        CHECK(printTree("a = [[[1]]]") == "a = [\n    [\n        [1],\n    ],\n]\n");
    }
    SECTION("a flat array too wide for one line opens up") {
        const std::string printed = printTree(
            "a = [1111111111, 2222222222, 3333333333, 4444444444, 5555555555, 6666666666, 7777777777]");
        CHECK(printed.starts_with("a = [\n    1111111111,\n"));
        CHECK(printed.ends_with("    7777777777,\n]\n"));
    }
    SECTION("strings are escaped back") {
        CHECK(printTree(R"(s = "q\" b\\ n\n t\t r\r")") == "s = \"q\\\" b\\\\ n\\n t\\t r\\r\"\n");
    }
    SECTION("printing what it printed changes nothing") {
        const std::string once = printTree(
            "name = \"cord\"\ngrid = [[1, 2], [3, 4]]\n"
            "player = { name = \"bob\", pos = { x = 1.5, y = -2.0 } }\n"
            "entities = [{ name = \"a\", hp = 10 }, { name = \"b\", hp = 20 }]\n");
        CHECK(printTree(once) == once);
    }
}

TEST_CASE("write gives the config as text", "[write]") {
    const cord::Result<std::string> result = cord::write(sampleGame());
    INFO(trace(result));
    REQUIRE(result.value.has_value());
    CHECK(result.diagnostics.empty());
    CHECK(*result.value ==
        "name = \"a \\\"quoted\\\"\\tname\\n\"\n"
        "port = 1\n"
        "ratio = -0.75\n"
        "verbose = true\n"
        "tags = [\"fast\", \"small\"]\n"
        "grid = [\n"
        "    [1, 2],\n"
        "    [3, 4],\n"
        "]\n"
        "entities = [\n"
        "    {\n"
        "        name = \"a\",\n"
        "        pos = { x = 1.5, y = -2.0 },\n"
        "        hp = 10,\n"
        "        armor = 5,\n"
        "    },\n"
        "    {\n"
        "        name = \"b\",\n"
        "        pos = { x = 0.1, y = 3.0 },\n"
        "        hp = 20,\n"
        "    },\n"
        "]\n"
        "motd = \"hi\"\n");
}

TEST_CASE("What write gives parses back to the same value", "[write][roundtrip]") {
    SECTION("a full config") {
        const Game game = sampleGame();
        const cord::Result<Game> back = roundTrip(game);
        REQUIRE(back.value.has_value());
        CHECK(back.diagnostics.empty());
        CHECK(*back.value == game);
    }
    SECTION("an empty optional is left out, and reads back empty") {
        Game game;
        game.motd = std::nullopt;
        const cord::Result<std::string> written = cord::write(game);
        REQUIRE(written.value.has_value());
        CHECK(written.value->find("motd") == std::string::npos);

        const cord::Result<Game> back = cord::parse<Game>(*written.value);
        REQUIRE(back.value.has_value());
        CHECK(back.diagnostics.empty());
        CHECK_FALSE(back.value->motd.has_value());
    }
    SECTION("integer limits") {
        CHECK(roundTrip(Numbers<std::int8_t>{-128}).value == Numbers<std::int8_t>{-128});
        CHECK(roundTrip(Numbers<std::int64_t>{std::numeric_limits<std::int64_t>::min()}).value
            == Numbers<std::int64_t>{std::numeric_limits<std::int64_t>::min()});
        CHECK(roundTrip(Numbers<std::uint64_t>{std::numeric_limits<std::uint64_t>::max()}).value
            == Numbers<std::uint64_t>{std::numeric_limits<std::uint64_t>::max()});
    }
    SECTION("floats come back bit for bit") {
        for (const double value : {0.1, -0.75, 3.0, 1e20, 1e-300, std::numeric_limits<double>::max(),
                                   std::numeric_limits<double>::denorm_min(), -0.0}) {
            INFO("value: " << value);
            CHECK(roundTrip(Numbers<double>{value}).value == Numbers<double>{value});
        }
        for (const float value : {0.1f, 1e20f, std::numeric_limits<float>::max()}) {
            INFO("value: " << value);
            CHECK(roundTrip(Numbers<float>{value}).value == Numbers<float>{value});
        }
    }
}

TEST_CASE("Floats are written the way the grammar reads them", "[write]") {
    SECTION("a whole number gets .0") {
        CHECK(cord::write(Numbers<double>{3}).value == "value = 3.0\n");
    }
    SECTION("never with an exponent") {
        const auto result = cord::write(Numbers<double>{1e20});
        REQUIRE(result.value.has_value());
        CHECK(*result.value == "value = 100000000000000000000.0\n");
    }
    SECTION("negative zero keeps its sign") {
        CHECK(cord::write(Numbers<double>{-0.0}).value == "value = -0.0\n");
    }
}

TEST_CASE("Values the grammar can't hold are write errors", "[write]") {
    SECTION("NaN") {
        const auto result = cord::write(Numbers<double>{std::numeric_limits<double>::quiet_NaN()});
        INFO(trace(result));
        CHECK_FALSE(result.value.has_value());
        REQUIRE(result.diagnostics.size() == 1);
        CHECK(result.diagnostics[0].severity == cord::Severity::Error);
        CHECK(result.diagnostics[0].path == "value");
    }
    SECTION("infinity") {
        const auto result = cord::write(Numbers<float>{-std::numeric_limits<float>::infinity()});
        CHECK_FALSE(result.value.has_value());
        CHECK(result.hasErrors());
    }
    SECTION("an empty optional inside an array") {
        const auto result = cord::write(Holes{.values = {1, std::nullopt, 3, std::nullopt}});
        INFO(trace(result));
        CHECK_FALSE(result.value.has_value());
        REQUIRE(result.diagnostics.size() == 2);
        CHECK(result.diagnostics[0].path == "values[1]");
        CHECK(result.diagnostics[1].path == "values[3]");
    }
    SECTION("deep in the tree, with its path") {
        Game game;
        game.entities.resize(2);
        game.entities[1].pos.x = std::numeric_limits<float>::quiet_NaN();
        const auto result = cord::write(game);
        INFO(trace(result));
        CHECK_FALSE(result.value.has_value());
        REQUIRE(result.diagnostics.size() == 1);
        CHECK(result.diagnostics[0].path == "entities[1].pos.x");
    }
}

TEST_CASE("Checks run before writing", "[write][check]") {
    SECTION("values that pass are written") {
        const auto result = cord::write(Limits{.port = 80, .timeout = 5});
        INFO(trace(result));
        REQUIRE(result.value.has_value());
        CHECK(*result.value == "port = 80\ntimeout = 5\n");
    }
    SECTION("a value that fails is a write error with its path, and nothing is written") {
        const auto result = cord::write(Limits{.port = 0, .timeout = std::nullopt});
        INFO(trace(result));
        CHECK_FALSE(result.value.has_value());
        REQUIRE(result.diagnostics.size() == 1);
        CHECK(result.diagnostics[0].path == "port");
        CHECK(result.diagnostics[0].message == "Must be positive");
    }
    SECTION("every failing check of every member is reported") {
        const auto result = cord::write(Limits{.port = -5000, .timeout = -1});
        INFO(trace(result));
        REQUIRE(result.diagnostics.size() == 2);
        CHECK(result.diagnostics[0].message == "Must be positive");
        CHECK(result.diagnostics[1].path == "timeout");
    }
    SECTION("an empty optional is not checked, and writes no key") {
        const auto result = cord::write(Limits{.port = 1, .timeout = std::nullopt});
        INFO(trace(result));
        REQUIRE(result.value.has_value());
        CHECK(*result.value == "port = 1\n");
    }
}

TEST_CASE("each() runs before writing too", "[write][check][each]") {
    const auto result = cord::write(Tagged{.tags = {1, 0}});
    INFO(trace(result));
    CHECK_FALSE(result.value.has_value());
    REQUIRE(result.diagnostics.size() == 1);
    CHECK(result.diagnostics[0].message == "[1] Must be at least 1, got 0");
}

TEST_CASE("writeFile writes the config to disk", "[write][file]") {
    const TempDir dir;
    const std::filesystem::path path = dir.path / "game.cord";

    SECTION("with a header naming the caller, then the config") {
        const auto result = cord::writeFile(path.string(), sampleGame());
        INFO(trace(result));
        REQUIRE(result.value.has_value());
        CHECK(readFile(path) == *result.value);
        CHECK(result.value->starts_with("# Programmatically written by "));
        CHECK(result.value->find("(test_write.cpp:") != std::string::npos);

        const cord::Result<Game> back = cord::parseFile<Game>(path.string());
        REQUIRE(back.value.has_value());
        CHECK(*back.value == sampleGame());
    }
    SECTION("without the header, the same text as write") {
        const auto result = cord::writeFile(path.string(), sampleGame(), false);
        REQUIRE(result.value.has_value());
        CHECK(readFile(path) == *cord::write(sampleGame()).value);
    }
    SECTION("replaces what was there") {
        std::ofstream(path) << "old content that is much longer than the new one, to catch a missing truncate\n";
        REQUIRE(cord::writeFile(path.string(), Numbers<int>{1}, false).value.has_value());
        CHECK(readFile(path) == "value = 1\n");
    }
    SECTION("a write error leaves the file untouched") {
        std::ofstream(path) << "value = 1\n";
        const auto result = cord::writeFile(path.string(), Numbers<double>{std::numeric_limits<double>::infinity()});
        CHECK_FALSE(result.value.has_value());
        CHECK(readFile(path) == "value = 1\n");
    }
    SECTION("a path that can't be written is an error") {
        const auto result = cord::writeFile((dir.path / "missing" / "game.cord").string(), Numbers<int>{1});
        CHECK_FALSE(result.value.has_value());
        REQUIRE(result.diagnostics.size() == 1);
        CHECK(result.diagnostics[0].severity == cord::Severity::Error);
    }
}
