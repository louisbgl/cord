# cord, a Config Reader

[![Tests](https://github.com/louisbgl/cord/actions/workflows/test.yml/badge.svg)](https://github.com/louisbgl/cord/actions)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)
![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen.svg)
![License](https://img.shields.io/badge/license-MIT-blue.svg)

Header-only C++20 library that loads config files straight into your own structs, and saves
them back.

No more string lookups spread over the code, typos in keys that silently do nothing, or errors
with no idea where:

- **Your config is a plain struct.** List its keys once in a `describe` function, and cord fills
  it. Then you just read `config.port`.
- **Nesting just works.** Structs in structs, vectors of structs, vectors of vectors, optionals.
- **Mistakes get pointed at.** Every error and warning has a line, a column and a path, like
  ``[CORD] Error 11:35 `enemies[1].spawn.x`: Expected a number``. Unknown keys, absent keys and
  duplicates are warnings, not silence. All problems are reported at once, not one per run.
  Your own checks can point into the file too: every value read keeps its position.
- **Rules sit next to the keys.** `.required()`, `.min(1).max(65535)`, `.oneOf({"easy", "hard"})`
  or a check of your own, chained on the `add`. They're checked when reading, and again before saving.
- **Saving is one call.** Change the struct, `writeFile` it, and it reads back to the exact same
  values.
- **A small, strict format.** `key = value`, `#` comments, arrays and objects, trailing commas.
  Every rule is written down in a [grammar](docs/grammar.md), so there's no guessing.
- **Just one header,** no dependencies.

### At a glance

```
# game.cord
window  = { width = 1920, height = 1080 }
volume  = 0.8
enemies = [
    { name = "slime", hp = 10 },
    { name = "bat", hp = 4 },
]
```

```cpp
#include "cord.hpp"

struct Window { int width = 800; int height = 600; };
struct Enemy  { std::string name; int hp = 1; };
struct Config {
    Window window;
    float volume = 1.0f;
    std::vector<Enemy> enemies;
};

void describe(cord::Struct<Window>& s) { s.add("width", &Window::width); s.add("height", &Window::height); }
void describe(cord::Struct<Enemy>& s)  { s.add("name", &Enemy::name).required(); s.add("hp", &Enemy::hp).min(1); }
void describe(cord::Struct<Config>& s) {
    s.add("window", &Config::window);
    s.add("volume", &Config::volume).min(0.0f).max(1.0f);
    s.add("enemies", &Config::enemies);
}

int main() {
    auto result = cord::parseFile<Config>("game.cord");
    Config config;
    if (!result.get(config)) {
        result.printErrors();
        return 1;
    }
    // config is ready to use
}
```

### Supported types

| C++ type | Config value |
|---|---|
| `bool` | `true` / `false` |
| integers (`int`, `unsigned`, `std::int64_t`, ...) | an integer, range-checked against the type |
| `float`, `double`, `long double` | a number, an integer like `1` works too |
| `std::string` | a string |
| `std::vector<T>` | an array, `T` any supported type |
| `std::optional<T>` | the value of `T`, or no key at all |
| a struct with a `describe` | an object |

These combine freely: `std::vector<std::vector<int>>`, `std::vector<Enemy>`,
`std::optional<Window>`...

A member of any other type (`char`, pointers, `std::map`, a struct without `describe`, ...) is a
compile error pointing at the `add` call.

## Contents

- [Requirements](#requirements)
- [Installation](#installation)
- [Config file format](#config-file-format)
- [Describing your structs](#describing-your-structs)
- [Modifiers and checks](#modifiers-and-checks)
- [Parsing](#parsing)
- [Errors and warnings](#errors-and-warnings)
- [Writing](#writing)
- [Limitations](#limitations)
- [Examples](#examples)
- [Building and testing](#building-and-testing)

## Requirements

- A C++20 compiler whose standard library has floating point `std::from_chars` and `std::to_chars`
  (GCC 11 or later).
- Tested on Linux. macOS and Windows are not tested yet.

## Installation

cord ships as a single header. You only need `cord.hpp`.

### Option 1: download the header

```bash
curl -O https://raw.githubusercontent.com/louisbgl/cord/main/cord.hpp
```

```cpp
#include "cord.hpp"
```

### Option 2: CMake FetchContent

```cmake
include(FetchContent)
FetchContent_Declare(cord
    GIT_REPOSITORY https://github.com/louisbgl/cord.git
    GIT_TAG v2.2.0  # or any other release tag
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(cord)

target_link_libraries(your_app PRIVATE cord)
```

```cpp
#include "cord.hpp"
```

Pulled in this way, cord uses the single header and builds neither its tests nor its examples.

| CMake option | Default | Effect |
|---|---|---|
| `CORD_SINGLE_HEADER` | `ON` when pulled in, `OFF` when cord is the top-level project | Use the generated `cord.hpp` at the repo root instead of the headers in `src/` |
| `CORD_BUILD_TESTS` | `ON` only when top-level | Build the test suite |
| `CORD_BUILD_EXAMPLES` | `ON` only when top-level | Build the examples |
| `CORD_COVERAGE` | `OFF` | Add the `coverage` and `coverage-html` targets |

## Config file format

```
# comments run to end of line
name    = "cord"            # string, double quotes only
port    = 8080              # int
ratio   = -0.75             # float, needs digits on both sides of the dot
verbose = false             # bool, lowercase only
empty   = []                # empty array

tags = ["fast", "small",]   # trailing comma allowed
grid = [[1, 2], [3, 4]]     # arrays nest

player = { name = "bob", pos = { x = 1.5, y = -2.0 } }

# arrays and objects can span lines, commas still separate elements
entities = [
    { name = "a", hp = 10 },
    { name = "b", hp = 20 },
]
```

- **Entries:** `key = value`, one per line. Blank lines and comment lines are fine.
- **Keys:** a letter or `_`, then letters, digits, `_` or `-`. Case-sensitive. No dots, and
  `true`/`false` can't be keys.
- **Strings:** always double-quoted. Escapes: `\"`, `\\`, `\n`, `\t`, `\r`. UTF-8 passes through as is.
- **Numbers:** `42`, `-7`, `3.14`, `-0.5`. No `.5`, `5.`, exponents (`1e5`) or hex (`0xFF`).
- **Bools:** `true` or `false`, lowercase.
- **Arrays:** `[a, b, c]`. Elements can be anything, including arrays and objects.
- **Objects:** `{ key = value, ... }`, they fill a struct member.
- **Comments:** `#` to end of line, anywhere outside a string.
- Arrays and objects can span lines and take one trailing comma. They nest up to 256 levels.
- Line endings can be `\n` or `\r\n`. A UTF-8 BOM at the start is skipped.

The full grammar, with every rule, is in [`docs/grammar.md`](docs/grammar.md).

## Describing your structs

cord fills your own structs. For each one, write a `describe` function that binds keys to
members:

```cpp
struct Server {
    std::string host = "localhost";
    int port = 8080;
    std::optional<std::string> motd;
};

void describe(cord::Struct<Server>& s) {
    s.add("host", &Server::host);
    s.add("port", &Server::port);
    s.add("motd", &Server::motd);
}
```

- `describe` is a free function, found through the struct's namespace (ADL). Put it next to the struct.
- It must be declared before anything parses that struct, including the `describe` of a struct
  that contains it. Innermost structs first.
- The struct must be default constructible. cord builds a `T{}` and fills it, so the
  initializers are the defaults.
- `describe` runs once per type, the first time it's needed.
- Members can be any of the [supported types](#supported-types).

### What happens with each key

| Situation | Result |
|---|---|
| Key present, value fits | The member is set |
| Key absent | Warning, the member keeps its initializer |
| Key absent, member is `.defaulted()` | Silent, the member keeps its initializer |
| Key absent, member is `.required()` | Error |
| Key absent, member is a `std::optional` | Silent, the member stays empty |
| Value fails a check (`.min()`, `.oneOf()`...) | Error |
| Unknown key | Warning, the key is skipped |
| Same key twice | Warning, the last one wins |
| Wrong type, or a number too big for the type | Error |

The same rules apply to the keys inside an object.

## Modifiers and checks

`add` returns a handle you can chain on, to say more about a key than its type does:

```cpp
void describe(cord::Struct<Server>& s) {
    s.add("name", &Server::name).required();
    s.add("port", &Server::port).defaulted().min(1).max(65535);
    s.add("mode", &Server::mode).oneOf({"easy", "normal", "hard"});
    s.add("admins", &Server::admins).max(4).each(cord::min(3));
}
```

[examples/modifiers](examples/modifiers/) uses every one of them, with a config that breaks them.

### Presence

What an absent key means:

| Modifier | Key absent |
|---|---|
| none | Warning, the member keeps its initializer |
| `.required()` | Error: there's no good default |
| `.defaulted()` | Silent: the initializer is the expected value |
| a `std::optional` member | Silent, the optional stays empty |

- `.required()` and `.defaulted()` together don't compile, they contradict each other. Neither
  compiles on a `std::optional`: it's already allowed to be absent.
- A modifier only speaks for its own key. A required key inside a struct is only looked for when
  that struct's own key is there: mark the struct's key `.required()` too if it must always be
  there. That's what lets an optional struct say "no replica is fine, but a replica needs a host".

### Checks

Which values are accepted. A value that fails is an error, at its position, with the reason:

```
[CORD] Error 4:15 `max_players`: Must be at most 64, got 100
[CORD] Error 7:8 `mode`: Must be one of "easy", "normal", "hard", got "expert"
[CORD] Error 10:10 `admins`: [1] Must have at least 3 characters, got 2
```

| Check | On a number | On a `std::string` | On a `std::vector` |
|---|---|---|---|
| `.min(n)` / `.max(n)` | the value | its length, in bytes | its number of elements |
| `.oneOf({...})` | one of these numbers | one of these strings | |
| `.each(check)` | | | runs `check` on every element |
| `.check(fn)` | anything | anything | anything |

- **Your own check:** `.check(fn)` takes any callable that receives the value and returns an
  empty string if it's fine, else the error message:

  ```cpp
  s.add("port", &Server::port).check([](const int& port) {
      return port % 2 == 0 ? "" : "Must be even";
  });
  ```

- **Per element:** `.each(cord::min(3))` checks every element of a vector, and reports each one
  that fails with its index: `[1] Must have at least 3 characters, got 2`. Checks are callables,
  so they nest for vectors of vectors: `.each(cord::each(cord::min(0)))` reports `[2][1] ...`.
  `cord::min()`, `cord::max()`, `cord::oneOf()` and `cord::each()` are the same checks, to pass
  to `.each()` or `.check()`.
- Checks chain, and run in order: `.min(1).max(10)`. Every failure is reported.
- They run only on a value that was read successfully, never on an absent key: the initializer
  is kept as it is.
- On a `std::optional`, they apply to the value inside, when there is one.
- **They also run before writing**, so a value changed in code can't produce a file that fails the
  next read. A failure is a write error, and nothing is written.
- A check that doesn't fit the member is a compile error that says why, e.g. `.min()` on a `bool`,
  `.oneOf({"a"})` on an `int`, or `.oneOf({})`.

### Key names

Keys given to `add` must follow the [key rule](docs/grammar.md#1-lexical-grammar) (letters, digits,
`_` and `-`, not starting with a digit), not be `true` or `false`, and not be added twice in the
same struct. Otherwise the key could never be read. In a debug build, a bad key stops the program
like a failed `assert`, with the line of the faulty `add`:

```
game.cpp:42: [CORD] "max players" isn't a valid key: a key starts with a letter or '_', ...
```

In a release build (`NDEBUG`), the check is compiled out.

## Parsing

```cpp
auto result = cord::parse<Config>(text);           // from a string
auto result = cord::parseFile<Config>("game.cord"); // from a file
```

Both return a `cord::Result<Config>`:

```cpp
struct Result<T> {
    std::optional<T> value;               // empty if there was any error
    std::vector<Diagnostic> diagnostics;  // errors and warnings, in the order found
    std::unordered_map<std::string, Location> positions;  // where each value read is, by path

    bool get(T& out) const;               // copies value into out, false if there is none
    std::optional<Location> positionOf(const std::string& path) const;  // see below
    bool hasErrors() const;
    bool hasWarnings() const;
    void printErrors(std::ostream& out = std::cerr, std::size_t max_printed = SIZE_MAX) const;
    void printWarnings(std::ostream& out = std::cerr, std::size_t max_printed = SIZE_MAX) const;
    void printDiagnostics(std::ostream& out = std::cerr, std::size_t max_printed = SIZE_MAX) const;
};
```

The usual pattern:

```cpp
auto result = cord::parseFile<Config>("game.cord");
Config config;
if (!result.get(config)) {
    result.printErrors();
    return 1;
}
result.printWarnings();
```

A file that can't be opened is reported like any other error.

## Errors and warnings

- **Error:** the config is invalid. `value` is empty.
- **Warning:** the config is usable. `value` is there, and the warning is worth a look.

cord collects every problem it can instead of stopping at the first one. One exception: after a
syntax error, binding is skipped and only syntax errors are reported, so a broken line doesn't
cause a pile of follow-up errors. After a syntax error, parsing resumes on the next line, and stops
if that line fails too.

Printed, a diagnostic looks like this:

```
[CORD] Error 11:35 `enemies[1].spawn.x`: Expected a number
[CORD] Error 3:8: Unexpected character: '@'
[CORD] Warning `motd`: Absent key, keeping its default
[CORD] Warning 4:5 `window.depth`: Unknown key, skipped
```

The position is `line:column`, left out for absent keys. The path is in backticks, left out
for syntax errors. Unknown and duplicate keys are reported at the key, everything else at the
value.

Each `cord::Diagnostic` holds the same information, with the whole span of what it points at:

```cpp
struct Diagnostic {
    Severity severity;     // Severity::Error or Severity::Warning
    Span span;             // all zero when there is no position
    std::string path;      // e.g. "enemies[1].spawn.x", empty for syntax errors
    std::string message;
};

struct Span {
    std::size_t line, column;          // where it starts, 1-based, columns in bytes
    std::size_t end_line, end_column;  // one past where it ends
};
```

`cord::toString(diagnostic)` and `std::cout << diagnostic` give the printed form, which shows
the start only. The end is there to underline the whole value, e.g. under `"inc"`:

```
   3 | includes = ["include", "inc", "notes.txt"]
     |                         ^~~~~
```

### Pointing at a value from your own checks

Some checks only your program can make: a folder that must exist, two names that must differ.
To report them at the right place in the file, ask the result where a value was read from, by
the same path a diagnostic uses:

```cpp
auto result = cord::parseFile<Config>("breakit.cord");
Config config;
if (!result.get(config)) { result.printErrors(); return 1; }

for (std::size_t i = 0; i < config.includes.size(); i++) {
    if (std::filesystem::is_directory(config.includes[i])) continue;
    const std::string path = "includes[" + std::to_string(i) + "]";
    const auto where = result.positionOf(path);  // set: includes[i] was read
    result.diagnostics.push_back({cord::Severity::Error, where->value, path,
                                  "folder `" + config.includes[i] + "` does not exist"});
}
result.printErrors();  // cord's errors and yours, printed the same way
```

`positionOf` returns a `cord::Location`, or `std::nullopt` for a path that wasn't read (absent,
unknown, or after a syntax error):

```cpp
struct Location {
    std::optional<Span> key;  // the key, empty for an array element
    Span value;               // the value, all of it: an array spans its brackets
};
```

To point at a key when there is one, and at the value otherwise:
`where->key.value_or(where->value)`.

Positions are kept even when the config has errors, as long as it had no syntax error.

## Writing

cord can write a struct back out, through the same `describe`:

```cpp
auto text = cord::write(config);                    // Result<std::string>
auto saved = cord::writeFile("game.cord", config);  // writes the file
if (saved.hasErrors()) saved.printErrors();
```

- Keys come out in `describe` order, with one top-level key per line. Small flat arrays and
  objects stay on one line, bigger ones get one element per line.
- An empty `std::optional` member writes no key, so it reads back empty.
- The whole file is regenerated from the struct. Comments, blank lines and spacing from the
  original file are not kept.
- Floats are written so they read back to exactly the same value.
- `value` holds the text that was written.
- On an error nothing is written, and an existing file is left untouched. Errors:
  - a NaN or infinite float, since the format has no syntax for them
  - an empty `std::optional` inside a vector, since the format has no `null`
  - a value that fails one of its [checks](#checks), so the file could never be read back
  - a file that can't be opened for writing

`writeFile` starts the file with a comment naming the code that wrote it:

```
# Programmatically written by void save(const Config&) (game.cpp:42)

window = { width = 1920, height = 1080 }
volume = 0.5
```

Pass `false` as the third argument to leave it out: `cord::writeFile("game.cord", config, false)`.

## Limitations

- **No pointers.** An address means nothing after a restart, so pointer members are a compile
  error. Store an id or an index instead, and rebuild the links after reading:

  ```cpp
  struct Unit { std::string name; int target_id = -1; };  // instead of Unit* target
  ```

- **No maps, no custom value types.** Only the types listed in
  [supported types](#supported-types).
- **Initializers aren't checked.** A member keeps its initializer when its key is absent, even if
  that initializer fails the member's own checks (`int port = 0;` with `.min(1)`). Writing it then
  fails. Give such members a valid initializer, or make them `std::optional`.
- **A failed check points at the whole value.** For a vector checked with `.each()`, the error
  is at the array, and the message gives the failing indices.
- **Keys are flat.** There are no sections or dotted keys, use objects to group things.
- **Writing doesn't keep comments** or the layout of the original file.

## Examples

Build them, then run them from the repo root (the config paths are relative to it):

```bash
cmake -S . -B build && cmake --build build

./build/examples/basic/basic
./build/examples/nested/nested
./build/examples/modifiers/modifiers
./build/examples/roundtrip/roundtrip
```

- **[basic](examples/basic/)**: one struct, one `describe`, parse a file.
- **[nested](examples/nested/)**: structs inside structs, and a vector of structs.
- **[modifiers](examples/modifiers/)**: required and defaulted keys, every check, and a config that breaks them.
- **[roundtrip](examples/roundtrip/)**: read settings, change them, write them back with `writeFile`.

## Building and testing

Requires CMake 3.21+ and a C++20 compiler.

```bash
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

`scripts/test.sh` does all three, with the tests turned on. Arguments go to ctest: `scripts/test.sh -R min`.

`./build/tests/error_gallery` prints every error and warning message cord can produce.

Coverage (needs `lcov`):

```bash
cmake -S . -B build -DCORD_COVERAGE=ON
cmake --build build --target coverage        # summary
cmake --build build --target coverage-html   # report in build/coverage_html/
```

The single header is generated from `src/` by:

```bash
python3 scripts/gen_single_header.py
```

CI regenerates and commits it on every push to `main` that touches `src/`.

## License

MIT, see [LICENSE](LICENSE).
