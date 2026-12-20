#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "compile_error.hpp"
#include "context.hpp"
#include "converter.hpp"
#include "diagnostic.hpp"
#include "node.hpp"
#include "parser.hpp"
#include "printer.hpp"
#include "span.hpp"
#include "struct.hpp"

namespace cord {

/**
 * @brief What parse<T> made of a config: the value if it is valid, and everything worth reporting.
 */
template <class T>
struct Result {
    std::optional<T> value;                                ///< Empty if any error was found.
    std::vector<Diagnostic> diagnostics;                   ///< Errors and warnings, in the order they were found.
    std::unordered_map<std::string, Location> positions{}; ///< Where each value read is, by path. Kept even with errors.

    /**
     * @brief Copies the value into out.
     * @return false if there is no value, leaving out untouched.
     */
    [[nodiscard]] bool get(T& out) const {
        if (!value.has_value()) return false;
        out = *value;
        return true;
    }

    /** @brief Whether the config is invalid. Then value is empty. */
    [[nodiscard]] bool hasErrors() const {
        for (const auto& d : diagnostics) {
            if (d.severity == Severity::Error) return true;
        }
        return false;
    }

    /** @brief Whether something is worth a look, even though the value may be usable. */
    [[nodiscard]] bool hasWarnings() const {
        for (const auto& d : diagnostics) {
            if (d.severity == Severity::Warning) return true;
        }
        return false;
    }

    /** @brief Prints the errors to out (std::cerr by default), one per line, stopping after max_printed. */
    void printErrors(std::ostream& out = std::cerr, std::size_t max_printed = SIZE_MAX) const {
        std::size_t printed = 0;
        for (const Diagnostic& d : diagnostics) {
            if (printed == max_printed) return;
            if (d.severity != Severity::Error) continue;
            out << d << "\n";
            printed++;
        }
    }

    /** @brief Prints the warnings to out (std::cerr by default), one per line, stopping after max_printed. */
    void printWarnings(std::ostream& out = std::cerr, std::size_t max_printed = SIZE_MAX) const {
        std::size_t printed = 0;
        for (const Diagnostic& d : diagnostics) {
            if (printed == max_printed) return;
            if (d.severity != Severity::Warning) continue;
            out << d << "\n";
            printed++;
        }
    }

    /** @brief Prints every diagnostic to out (std::cerr by default), in order, one per line, stopping after max_printed. */
    void printDiagnostics(std::ostream& out = std::cerr, std::size_t max_printed = SIZE_MAX) const {
        std::size_t printed = 0;
        for (const Diagnostic& d : diagnostics) {
            if (printed == max_printed) return;
            out << d << "\n";
            printed++;
        }
    }

    /**
     * @brief Where the value at path is in the source, and its key if it has one.
     *
     * Paths are written like Diagnostic::path, e.g. `entities[0].pos.x`.
     * @return std::nullopt if no value was read at path: absent, unknown, or never reached
     *         because of a syntax error.
     */
    [[nodiscard]] std::optional<Location> positionOf(const std::string& path) const {
        const auto it = positions.find(path);
        if (it == positions.end()) return std::nullopt;
        return it->second;
    }
};

/**
 * @brief Parses a config into a T, which needs a `describe(cord::Struct<T>&)`.
 *
 * With a syntax error, binding is skipped and only syntax errors are reported (docs/grammar.md, section 3).
 */
template <class T>
Result<T> parse(std::string_view source) {
    // A plain bool, or compilers follow the message with a long explanation of the concept.
    constexpr bool describable = Describable<T>;
    static_assert(describable, CORD_COMPILE_ERROR(
        "cord::parse<T> needs a struct with a describe(cord::Struct<T>&).\n"
        "Declare it before calling parse."));

    // Keeps a bad type from adding more errors after the one above.
    if constexpr (describable) {
        ParseResult parsed = Parser(source).parse();
        Result<T> result {
            .value = std::nullopt,
            .diagnostics = std::move(parsed.diagnostics),
        };
        if (!result.diagnostics.empty()) return result;

        Context ctx;
        T out{};
        const bool ok = description<T>().read(parsed.tree, out, ctx);
        result.diagnostics = ctx.diagnostics();
        result.positions = ctx.positions();
        if (!ok) return result;

        result.value = std::move(out);
        return result;
    }
}

/**
 * @brief Reads the file at path and parses it like parse<T>.
 *
 * A file that cannot be opened is reported as an error diagnostic, like any other invalid config.
 * parse<T> checks that T is describable, so a bad T gets the same compile error here.
 */
template <class T>
Result<T> parseFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        return Result<T>{
            .value = std::nullopt,
            .diagnostics = {Diagnostic{Severity::Error, {}, "", "Could not open " + path}},
        };
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return parse<T>(buffer.str());
}

template <class T>
Result<std::string> write(const T& config) {
    // A plain bool, or compilers follow the message with a long explanation of the concept.
    constexpr bool describable = Describable<T>;
    static_assert(describable, CORD_COMPILE_ERROR(
        "cord::write<T> needs a struct with a describe(cord::Struct<T>&).\n"
        "Declare it before calling write."));

    Result<std::string> result{};
    // Keeps a bad type from adding more errors after the one above.
    if constexpr (describable) {
        Context ctx{};
        Object obj{};
        bool ok = description<T>().write(config, obj, ctx);
        result = {
            .value = std::nullopt,
            .diagnostics = ctx.diagnostics(),
        };
        if (!ok) return result;
        result.value = Printer(obj).print();
    }
    return result;
}

/**
 * @brief Writes config to the file at path, replacing it, like write<T>.
 *
 * With header, the file starts with a comment naming the code that wrote it, e.g.
 * `# Programmatically written by void save(const Config&) (game.cpp:42)`.
 * On an error the file is left untouched. value is the text written, header included.
 */
template <class T>
Result<std::string> writeFile(const std::string& path, const T& config, bool header = true,
                              std::source_location caller = std::source_location::current()) {
    Result<std::string> result = write(config);
    if (!result.value.has_value()) return result;

    if (header) {
        const std::string file = std::filesystem::path(caller.file_name()).filename().string();
        result.value->insert(0, "# Programmatically written by " + std::string(caller.function_name())
            + " (" + file + ":" + std::to_string(caller.line()) + ")\n\n");
    }

    std::ofstream out(path, std::ios::binary);
    if (out.is_open()) out << *result.value;
    if (!out.is_open() || !out.good()) {
        result.value = std::nullopt;
        result.diagnostics.push_back(Diagnostic{Severity::Error, {}, "", "Could not write " + path});
    }
    return result;
}

} // namespace cord
