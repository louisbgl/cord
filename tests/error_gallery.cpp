// Every user-facing error and warning in one place, to read them and judge their wording.
// Not a test: nothing here is checked. Add a line whenever a new message appears in cord.
// Each diagnostic is printed as cord prints it, then its span is underlined in the source.
// Build and run: cmake --build build --parallel >/dev/null && ./build/tests/error_gallery

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cord.hpp"
#include "test_helpers.hpp"

namespace {

struct Server {
    std::string name = "default";
    int port = 8080;
    double ratio = 0.5;
    bool verbose = false;
};

void describe(cord::Struct<Server>& s) {
    s.add("name", &Server::name);
    s.add("port", &Server::port);
    s.add("ratio", &Server::ratio);
    s.add("verbose", &Server::verbose);
}

struct Pos {
    float x = 0;
    float y = 0;
};

struct Entity {
    std::string name;
    Pos pos;
};

struct World {
    std::vector<Entity> entities;
    std::optional<int> seed;
};

void describe(cord::Struct<Pos>& s) {
    s.add("x", &Pos::x);
    s.add("y", &Pos::y);
}

void describe(cord::Struct<Entity>& s) {
    s.add("name", &Entity::name);
    s.add("pos", &Entity::pos);
}

void describe(cord::Struct<World>& s) {
    s.add("entities", &World::entities);
    s.add("seed", &World::seed);
}

struct Database {
    std::string host;
    int port = 5432;
};

void describe(cord::Struct<Database>& s) {
    s.add("host", &Database::host).required();
    s.add("port", &Database::port).check([](const int& port) { return port > 0 ? "" : "Must be positive"; });
}

struct Limits {
    int port = 80;
    std::string name = "x";
    std::vector<int> tags;
    std::string mode = "easy";
    double ratio = 0.5;
    std::vector<std::vector<int>> grid;
};

void describe(cord::Struct<Limits>& s) {
    s.add("port", &Limits::port).min(1).max(65535).defaulted();
    s.add("name", &Limits::name).min(1).max(8).defaulted();
    s.add("tags", &Limits::tags).max(2).defaulted();
    s.add("mode", &Limits::mode).oneOf({"easy", "normal", "hard"}).defaulted();
    s.add("ratio", &Limits::ratio).oneOf({0.25, 0.5}).defaulted();
    s.add("grid", &Limits::grid).each(cord::each(cord::min(0))).defaulted();
}

/** One member of type T under the key `value`, so converter cases show no absent-key noise. */
template <class T>
struct Single {
    T value{};
};

template <class T>
void describe(cord::Struct<Single<T>>& s) {
    s.add("value", &Single<T>::value);
}

std::string_view lineOf(std::string_view source, std::size_t line) {
    for (std::size_t current = 1; current < line; current++) {
        const std::size_t newline = source.find('\n');
        if (newline == std::string_view::npos) return {};
        source.remove_prefix(newline + 1);
    }
    source = source.substr(0, source.find('\n'));
    if (source.ends_with('\r')) source.remove_suffix(1);
    return source;
}

// Underlines the span in its first line, like a compiler: `^` at the start, `~` up to the end.
// A span going on past this line ends with `...`, an empty one (at the end of the file) is a lone `^`.
void printSpan(std::string_view source, const cord::Span& span) {
    constexpr std::size_t max_width = 100;
    if (span.line == 0) return;
    const std::string_view line = lineOf(source, span.line);
    if (line.size() > max_width) {
        std::cout << "    (line " << span.line << " too long to show)\n";
        return;
    }
    const bool multiline = span.end_line != span.line;
    const std::size_t end = multiline ? line.size() + 1 : span.end_column;
    const std::size_t width = std::max<std::size_t>(end - span.column, 1);

    const std::string number = std::to_string(span.line);
    std::cout << "    " << number << " | " << line << "\n"
              << "    " << std::string(number.size(), ' ') << " | " << std::string(span.column - 1, ' ')
              << '^' << std::string(width - 1, '~') << (multiline ? "..." : "") << "\n";
}

void printDiagnostics(std::string_view source, const std::vector<cord::Diagnostic>& diagnostics) {
    if (diagnostics.empty()) std::cout << "  (nothing reported)\n";
    for (const cord::Diagnostic& diagnostic : diagnostics) {
        std::cout << "  " << diagnostic << "\n";
        printSpan(source, diagnostic.span);
    }
}

void printSource(std::string_view source) {
    constexpr std::size_t max_shown = 60;
    if (source.size() <= max_shown) {
        std::cout << show(source) << "\n";
    } else {
        std::cout << show(source.substr(0, max_shown)) << "... (" << source.size() << " bytes)\n";
    }
}

template <class T>
void bindSource(std::string_view source) {
    printSource(source);
    printDiagnostics(source, cord::parse<T>(source).diagnostics);
}

void syntax(std::string_view source) { bindSource<Server>(source); }

template <class T>
void value(std::string_view literal) { bindSource<Single<T>>("value = " + std::string(literal)); }

template <class T>
void write(std::string_view what, const T& config) {
    std::cout << what << "\n";
    printDiagnostics({}, cord::write(config).diagnostics);
}

void section(std::string_view title) { std::cout << "\n=== " << title << "\n"; }

} // namespace

int main() {
    section("Lexer: characters");
    syntax("@ = 1");
    syntax("a = @");
    syntax("db.host = \"x\"");

    section("Lexer: numbers");
    syntax("a = -");
    syntax("a = 1.");
    syntax("a = .5");
    syntax("a = 1e5");
    syntax("a = 0xFF");
    syntax("a = 123abc");

    section("Lexer: strings");
    syntax("a = \"oops");
    syntax("a = \"line one\nb = 1");
    syntax(R"(a = "bad \q")");

    section("Parser: entries");
    syntax("port 8080");
    syntax("fullscreen");
    syntax("a =");
    syntax("a =\nb = 1");
    syntax("= 1");
    syntax("1 = 2");
    syntax("\"a\" = 2");
    syntax("true = 1");
    syntax("a = 1  b = 2");
    syntax("name = bob");
    syntax("flag = True");
    syntax("a = = 1");
    syntax("]");
    syntax("a = ]");
    syntax("a = 1]");
    syntax("a = 1,");

    section("Parser: arrays");
    syntax("a = [1 2]");
    syntax("a = [,]");
    syntax("a = [1,,2]");
    syntax("a = [1}");
    syntax("a = [x = 1]");
    syntax("a = [");
    syntax("a = [1, 2");
    syntax("a = [[1, 2]");
    syntax("a = [1\nb = 2");

    section("Parser: objects");
    syntax("a = { x = 1 y = 2 }");
    syntax("a = { , }");
    syntax("a = { x }");
    syntax("a = { x = }");
    syntax("a = { 1 }");
    syntax("a = { x = 1 ]");
    syntax("a = {");
    syntax("a = { x = 1");

    section("Parser: nesting limit");
    syntax("a = " + std::string(257, '[') + std::string(257, ']'));

    section("Parser: several errors");
    syntax("a = @\nb = 1\nc = @");
    syntax("a = @\nb = @\nc = @");

    section("Converter: bool");
    value<bool>("1");
    value<bool>("\"true\"");

    section("Converter: integer");
    value<int>("\"8080\"");
    value<int>("8080.0");
    value<int>("true");
    value<int>("[]");
    value<int>("99999999999");
    value<int>("-99999999999");
    value<std::uint8_t>("256");
    value<unsigned>("-1");

    section("Converter: float");
    value<double>("\"1.5\"");
    value<double>("true");
    value<float>("1" + std::string(39, '0'));
    value<float>("1" + std::string(39, '0') + ".0");
    value<float>("0." + std::string(60, '0') + "1");

    section("Converter: string");
    value<std::string>("1");
    value<std::string>("{}");

    section("Converter: array and object");
    value<std::vector<int>>("{ a = 1 }");
    value<std::vector<int>>("[1, \"two\", 3]");
    value<std::vector<std::vector<int>>>("[[1], [2,\n  \"x\"]]");
    value<Pos>("[1, 2]");
    value<int>("[\n  1,\n  2,\n]");
    value<Pos>("{\n  x = 1,\n  y = \"2\"\n}");

    section("Struct: keys");
    bindSource<Server>("port = 1");
    bindSource<Server>("name = \"x\"\nport = 1\nratio = 1.5\nverbose = true\nextra = 2");
    bindSource<Server>("name = \"x\"\nport = 1\nport = 2\nratio = 1.5\nverbose = true");
    bindSource<World>("entities = []");

    section("Struct: required keys");
    bindSource<Database>("port = 1");
    value<std::vector<Database>>("[{ host = \"a\", port = 1 }, { port = 2 }]");

    section("Struct: built-in checks");
    bindSource<Limits>("port = 0\nname = \"\"\ntags = [1, 2, 3]");
    bindSource<Limits>("port = 70000\nname = \"far too long\"\nmode = \"expert\"\nratio = 0.3");
    bindSource<Limits>("grid = [[0, -1], [2], [-3, -4]]");

    section("Struct: checks (the message is the user's)");
    bindSource<Database>("host = \"a\"\nport = -1");

    section("Struct: nested paths");
    bindSource<World>("entities = [\n  { name = \"a\", pos = { x = 1, y = true } },\n  { name = 2 },\n]");
    bindSource<World>("entities = [{ name = \"a\", pos = { x = 1, y = 2, z = 3 } }]");
    bindSource<World>("entities = []\nseed = \"random\"");

    section("Struct: everything at once");
    bindSource<Server>("port = \"x\"\nport = true\nratio = \"y\"\nextra = 1");

    section("Writer");
    write("NaN", Single<double>{std::nan("")});
    write("infinity", Single<float>{std::numeric_limits<float>::infinity()});
    write("an empty optional inside an array",
          Single<std::vector<std::optional<int>>>{{1, std::nullopt}});

    section("Files");
    std::cout << "parseFile on a missing file\n";
    printDiagnostics({}, cord::parseFile<Server>("/nonexistent/cord/gallery.cord").diagnostics);
    std::cout << "writeFile into a missing folder\n";
    printDiagnostics({}, cord::writeFile("/nonexistent/cord/gallery.cord", Server{}).diagnostics);
}
