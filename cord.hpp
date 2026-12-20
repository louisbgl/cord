// cord v2.2.0, a config reader: https://github.com/louisbgl/cord
// Generated from src/ by scripts/gen_single_header.py, do not edit by hand.

#pragma once

#include <charconv>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <optional>
#include <ostream>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

// ---- compile_error.hpp ----

// Tools to turn a misuse of cord into a compile error that says what's wrong, instead of a wall of
// template errors. Nothing from cord in here, so any file can include it.

// Makes a static_assert message stand out in the compiler's output. Takes a string literal.
#define CORD_COMPILE_ERROR(message)                                                         \
    "\n\n"                                                                                  \
    "===================================== CORD =====================================\n"    \
    message "\n"                                                                            \
    "================================================================================\n"

namespace cord {

/**
 * @brief Always false, for a static_assert that must fire only if its template is used.
 *
 * A plain `static_assert(false)` fires as soon as the template is read, on older compilers. Depending on
 * a template parameter delays it until the template is instantiated.
 */
template <class...> inline constexpr bool never = false;

} // namespace cord

// ---- span.hpp ----

namespace cord {

/**
 * @brief Where something is in the source, from its first character to one past its last.
 *
 * Lines and columns are 1-based, columns counted in bytes. A value can cover several lines
 * (an array or an object), a single token never does.
 * All zero means no position, like an absent key or a value built for writing.
 */
struct Span {
    std::size_t line = 0;
    std::size_t column = 0;
    std::size_t end_line = 0;
    std::size_t end_column = 0;

    bool operator==(const Span&) const = default;
};

/**
 * @brief Where a value that was read is in the source, and where its key is.
 *
 * An array element has no key: key is empty and only value is set.
 */
struct Location {
    std::optional<Span> key;
    Span value;

    bool operator==(const Location&) const = default;
};

} // namespace cord

// ---- diagnostic.hpp ----

namespace cord {

/**
 * @brief An Error makes the config invalid, a Warning leaves the result usable.
 */
enum class Severity {
    Error,
    Warning,
};

/**
 * @brief A problem found in a config, in any stage.
 */
struct Diagnostic {
    Severity severity;
    Span span;
    std::string path; // Such as entities[0].pos.x. Empty for syntax errors.
    std::string message;
};

/**
 * @brief Formats a diagnostic for people to read, e.g. ``[CORD] Error 1:5 `port`: Expected an integer``.
 *
 * Only the start of the span is shown. The position is left out when there is none (0:0, like an
 * absent key), the path when it is empty.
 */
inline std::string toString(const Diagnostic& diagnostic) {
    const Span& span = diagnostic.span;
    std::string text = diagnostic.severity == Severity::Error ? "[CORD] Error" : "[CORD] Warning";
    if (span.line != 0) text += " " + std::to_string(span.line) + ":" + std::to_string(span.column);
    if (!diagnostic.path.empty()) text += " `" + diagnostic.path + "`";
    return text + ": " + diagnostic.message;
}

/** @brief Writes the diagnostic as toString() formats it. */
inline std::ostream& operator<<(std::ostream& stream, const Diagnostic& diagnostic) {
    return stream << toString(diagnostic);
}

} // namespace cord

// ---- node.hpp ----

namespace cord {

struct Bool {
    bool value;
};

/**
 * @brief An INT literal, as written. Its target type is only known at binding.
 */
struct Int {
    std::string text;
};

/**
 * @brief A FLOAT literal, as written. Its target type is only known at binding.
 */
struct Float {
    std::string text;
};

/**
 * @brief A STRING literal, without its quotes and with its escapes decoded.
 */
struct String {
    std::string value;
};

struct Node;
struct Entry;

using Array = std::vector<Node>;

/**
 * @brief Entries in source order. Duplicate keys are kept, binding warns about them.
 */
using Object = std::vector<Entry>;

/**
 * @brief An untyped value of the parsed tree, and where it is in the source.
 */
struct Node {
    std::variant<Bool, Int, Float, String, Array, Object> value;
    Span span{};
};

struct Entry {
    std::string key;
    Node value;
    Span key_span{};
};

} // namespace cord

// ---- context.hpp ----

namespace cord {

/**
 * @brief The state of one bind: the problems found so far, the path being read, and where each
 * value read is in the source.
 *
 * Every diagnostic takes the current path, e.g. `entities[0].pos.x`.
 * A problem with no token to point at, like an absent key, is at position 0:0.
 */
class Context {
public:
    /** @brief Reports an error at this node's position. */
    void error(const Node& node, std::string message) {
        _push(Severity::Error, node.span, std::move(message));
    }

    /** @brief Reports an error with no position. */
    void error(std::string message) {
        _push(Severity::Error, {}, std::move(message));
    }

    /** @brief Reports a warning at this node's position. */
    void warning(const Node& node, std::string message) {
        warning(node.span, std::move(message));
    }

    /** @brief Reports a warning at this span, e.g. a key rather than its value. */
    void warning(const Span& span, std::string message) {
        _push(Severity::Warning, span, std::move(message));
    }

    /** @brief Reports a warning with no position. */
    void warning(std::string message) {
        _push(Severity::Warning, {}, std::move(message));
    }

    /** @brief Enters a key: `pos` then `x` gives `pos.x`. Undo it with popPath(). */
    void pushKey(std::string_view key) {
        _marks.push_back(_path.size());
        if (!_path.empty()) _path += '.';
        _path += key;
    }

    /** @brief Enters the key of an entry being read, like pushKey(key), and records where it is. */
    void pushKey(std::string_view key, const Entry& entry) {
        pushKey(key);
        _positions.insert_or_assign(_path, Location{.key = entry.key_span, .value = entry.value.span});
    }

    /** @brief Enters an array element: `tags` then 2 gives `tags[2]`. Undo it with popPath(). */
    void pushIndex(std::size_t index) {
        _marks.push_back(_path.size());
        _path += '[' + std::to_string(index) + ']';
    }

    /** @brief Enters an array element being read, like pushIndex(index), and records where it is. */
    void pushIndex(std::size_t index, const Node& node) {
        pushIndex(index);
        _positions.insert_or_assign(_path, Location{.key = std::nullopt, .value = node.span});
    }

    /** @brief Leaves the last key or index entered. */
    void popPath() {
        _path.resize(_marks.back());
        _marks.pop_back();
    }

    const std::string& path() const { return _path; }
    const std::vector<Diagnostic>& diagnostics() const { return _diagnostics; }

    /** @brief Where each value read so far is, by path. Only the recording pushKey() and pushIndex() add to it. */
    const std::unordered_map<std::string, Location>& positions() const { return _positions; }

private:
    std::vector<Diagnostic> _diagnostics;
    std::unordered_map<std::string, Location> _positions;
    std::string _path;
    std::vector<std::size_t> _marks;

    void _push(Severity severity, Span span, std::string message) {
        _diagnostics.push_back(Diagnostic {
            .severity = severity,
            .span = span,
            .path = _path,
            .message = std::move(message),
        });
    }
};

} // namespace cord

// ---- traits.hpp ----

// Traits and concepts that only describe types. Nothing from cord in here, so any file can include it.

namespace cord {

/** @brief An integer type holding numbers. `bool` and the character types do not count. */
template <class T>
concept Integer = std::integral<T>
    && !std::same_as<T, bool>
    && !std::same_as<T, char>
    && !std::same_as<T, wchar_t>
    && !std::same_as<T, char8_t>
    && !std::same_as<T, char16_t>
    && !std::same_as<T, char32_t>;

/** @brief A type holding numbers: an Integer or a floating point type. */
template <class T>
concept Number = Integer<T> || std::floating_point<T>;

/** @brief Whether T is a std::optional. The standard library has no trait for it. */
template <class T> inline constexpr bool is_optional = false;
template <class T> inline constexpr bool is_optional<std::optional<T>> = true;

/** @brief Whether T is a std::vector. The standard library has no trait for it. */
template <class T> inline constexpr bool is_vector = false;
template <class T> inline constexpr bool is_vector<std::vector<T>> = true;

/** @brief The type a member's checks receive: M itself, or the value inside for a std::optional. */
template <class M> struct checked { using type = M; };
template <class M> struct checked<std::optional<M>> { using type = M; };
template <class M> using checked_t = typename checked<M>::type;

} // namespace cord

// ---- converter.hpp ----

namespace cord {

template <class T>
class Struct; // defined in struct.hpp

/**
 * @brief A struct with a `describe(cord::Struct<T>&)` that cord can find.
 *
 * The class check comes first: `Struct<int>` can't even be instantiated, which would be a hard error.
 */
template <class T>
concept Describable = std::is_class_v<T> && requires(Struct<T>& s) { describe(s); };

/**
 * @brief Converts one value of type T from a tree node. Knows nothing about keys.
 *
 * Each specialization has `static bool read(const Node&, T& out, Context&)`. It returns true when
 * `out` holds the value. Otherwise it has reported why to the context, and `out` is not valid.
 *
 * Not defined on purpose: a type with no specialization is a compile error.
 */
template <class T>
struct Converter;

/** @brief A type cord can read. */
template <class T>
concept Convertible = requires(const Node& node, T& out, Context& ctx) {
    { Converter<T>::read(node, out, ctx) } -> std::same_as<bool>;
};

template <>
struct Converter<bool> {
    static bool read(const Node& node, bool& out, Context& ctx) {
        const auto* value = std::get_if<Bool>(&node.value);
        if (!value) { ctx.error(node, "Expected a bool"); return false; }
        out = value->value;
        return true;
    }

    static bool write(const bool& in, Node& out, Context& ctx) {
        (void)ctx;
        out = {.value = Bool{.value = in}};
        return true;
    }
};

template <Integer T>
struct Converter<T> {
    static bool read(const Node& node, T& out, Context& ctx) {
        const auto* value = std::get_if<Int>(&node.value);
        if (!value) { ctx.error(node, "Expected an integer"); return false; }
        auto [ptr, ec] = std::from_chars(value->text.data(), value->text.data() + value->text.size(), out);
        if (ec != std::errc()) {
            ctx.error(node, value->text + " does not fit in this integer type");
            return false;
        }
        return true;
    }

    static bool write(const T& in, Node& out, Context& ctx) {
        (void)ctx;
        out = {.value = Int{.text = std::to_string(in)}};
        return true;
    }
};

template <std::floating_point T>
struct Converter<T> {
    static bool read(const Node& node, T& out, Context& ctx) {
        const std::string* text = nullptr;
        if (const auto* value = std::get_if<Float>(&node.value)) {
            text = &value->text;
        } else if (const auto* value = std::get_if<Int>(&node.value)) {
            text = &value->text;
        } else {
            ctx.error(node, "Expected a number");
            return false;
        }

        auto [ptr, ec] = std::from_chars(text->data(), text->data() + text->size(), out);
        if (ec != std::errc()) {
            ctx.error(node, *text + " does not fit in this floating point type");
            return false;
        }
        return true;
    }

    static bool write(const T& in, Node& out, Context& ctx) {
        if (!std::isfinite(in)) { ctx.error("Can't write NaN or infinity, cord has no syntax for them"); return false; }

        // Fixed notation: the shortest text that reads back to the same value, never an exponent
        // (1e+20 is not valid cord). 512 fits any float or double, only a huge long double overflows.
        char buffer[512];
        auto [end, ec] = std::to_chars(buffer, buffer + sizeof(buffer), in, std::chars_format::fixed);
        if (ec != std::errc()) { ctx.error("Number too long to write"); return false; }

        std::string text(buffer, end);
        if (text.find('.') == std::string::npos) text += ".0"; // the grammar needs digits.digits
        out = {.value = Float{.text = std::move(text)}};
        return true;
    }
};

template <>
struct Converter<std::string> {
    static bool read(const Node& node, std::string& out, Context& ctx) {
        const auto* value = std::get_if<String>(&node.value);
        if (!value) { ctx.error(node, "Expected a string"); return false; }
        out = value->value;
        return true;
    }

    static bool write(const std::string& in, Node& out, Context& ctx) {
        (void)ctx;
        out = {.value = String{.value = in}};
        return true;
    }
};

/**
 * @brief T's description, built by its describe() on the first call only, then shared.
 */
template <Describable T>
const Struct<T>& description() {
    static const Struct<T> cached = [] {
        Struct<T> s;
        describe(s);
        return s;
    }();
    return cached;
}

template <Describable T>
struct Converter<T> {
    static bool read(const Node& node, T& out, Context& ctx) {
        const auto* object = std::get_if<Object>(&node.value);
        if (!object) { ctx.error(node, "Expected an object"); return false; }
        return description<T>().read(*object, out, ctx);
    }

    static bool write(const T& in, Node& out, Context& ctx) {
        Object obj{};
        bool ok = description<T>().write(in, obj, ctx);
        out = {.value = std::move(obj)};
        return ok;
    }
};

template <Convertible T>
struct Converter<std::vector<T>> {
    static bool read(const Node& node, std::vector<T>& out, Context& ctx) {
        const auto* array = std::get_if<Array>(&node.value);
        if (!array) { ctx.error(node, "Expected an array"); return false; }
        
        bool ok = true;
        out.clear();
        out.reserve(array->size());
        for (std::size_t i = 0; i < array->size(); i++) {
            ctx.pushIndex(i, array->at(i));
            T element{};
            if (!Converter<T>::read(array->at(i), element, ctx)) ok = false;
            else out.push_back(std::move(element));
            ctx.popPath();
        }
        return ok;
    }

    static bool write(const std::vector<T>& in, Node& out, Context& ctx) {
        bool ok = true;
        Array arr{};
        for (std::size_t i = 0; i < in.size(); i++) {
            ctx.pushIndex(i);
            Node node{};
            if (!Converter<T>::write(in.at(i), node, ctx)) ok = false;
            else arr.push_back(std::move(node));
            ctx.popPath();
        }
        out = {.value = std::move(arr)};
        return ok;
    }
};

template <Convertible T>
struct Converter<std::optional<T>> {
    static bool read(const Node& node, std::optional<T>& out, Context& ctx) {
        T element{};
        if (!Converter<T>::read(node, element, ctx)) {
            out = std::nullopt;
            return false;
        }
        out = std::move(element);
        return true;
    }

    static bool write(const std::optional<T>& in, Node& out, Context& ctx) {
        // Member::write skips an empty optional member, so an empty one only gets here from inside
        // an array, e.g. std::vector<std::optional<int>>{1, std::nullopt}.
        if (!in.has_value()) { ctx.error("Can't write an empty optional inside an array, cord has no null"); return false; }
        return Converter<T>::write(*in, out, ctx);
    }
};

} // namespace cord

// ---- lexer.hpp ----

namespace cord {

/**
 * @brief Kinds of token produced by the lexer. See docs/grammar.md, section 1.
 */
enum class TokenType {
    Key,
    Bool,
    Int,
    Float,
    String,
    Equals,
    Comma,
    LBracket,
    RBracket,
    LBrace,
    RBrace,
    Newline,
    Eof,
    Error, // Not in the grammar: invalid input, reported by the parser when it reaches it.
};

/**
 * @brief A single token and where it starts in the source.
 */
struct Token {
    TokenType type;
    std::string_view lexeme;       // Raw slice of the source: a String keeps its quotes and undecoded escapes.
    std::size_t line = 1;          // 1-based.
    std::size_t column = 1;        // 1-based, counted in bytes.
    std::string_view message = {}; // Why the input is invalid. Set only on Error, points to a string literal.
};

/**
 * @brief Turns a config string into tokens, one at a time, on demand.
 *
 * Does not own the source: it must outlive the lexer and every token it returns.
 */
class Lexer {
public:
    explicit Lexer(std::string_view source) : _source(source) {
        // Some Windows editors start files with a UTF-8 byte order mark.
        if (_source.starts_with("\xEF\xBB\xBF")) _source.remove_prefix(3);
    }

    /**
     * @brief Scans and returns the next token.
     *
     * Skips whitespace and comments. Newlines inside brackets are dropped.
     * Once the end of the source is reached, every call returns Eof.
     */
    Token next() {
        _skipCommentedLines();
        _skipWhitespaces();
        if (_lexed >= _source.length()) return _createToken(TokenType::Eof, 0);

        if (_isValidFirstKeyChar(_peek())) return _getKeyToken();
        if (_peek() == '-' || _isDigit(_peek())) return _getNumberToken();
        if (_peek() == '\"') return _getStringToken();

        if (_source.substr(_lexed, 2) == "\r\n") return _createToken(TokenType::Newline, 2);
        switch (_peek()) {
            case '\n': return _createToken(TokenType::Newline, 1);
            case ',': return _createToken(TokenType::Comma, 1);
            case '=': return _createToken(TokenType::Equals, 1);
            case '{': return _createToken(TokenType::LBrace, 1);
            case '}': return _createToken(TokenType::RBrace, 1);
            case '[': return _createToken(TokenType::LBracket, 1);
            case ']': return _createToken(TokenType::RBracket, 1);
        }
        
        return _createToken(TokenType::Error, 1, "Unexpected character");
    }

    /**
     * @brief Whether text follows the KEY rule of docs/grammar.md, so it would lex as one Key token.
     *
     * `true` and `false` match the rule's characters but lex as Bool, so they are not keys.
     */
    static bool isKey(std::string_view text) {
        if (text.empty() || !_isValidFirstKeyChar(text.front())) return false;
        for (const char c : text) {
            if (!_isValidKeyChar(c)) return false;
        }
        return text != "true" && text != "false";
    }

private:
    std::string_view _source;
    std::size_t _lexed = 0;
    std::size_t _depth = 0; // brace or bracket depth
    std::size_t _line = 1;
    std::size_t _column = 1;

    Token _createToken(TokenType type, std::size_t size, std::string_view msg = {}) {
        Token t = {
            .type = type,
            .lexeme = _source.substr(_lexed, size),
            .line = _line,
            .column = _column,
            .message = msg,
        };
        if (type == TokenType::LBracket) _depth++;
        if (type == TokenType::LBrace)   _depth++;
        if (type == TokenType::RBracket && _depth > 0) _depth--;
        if (type == TokenType::RBrace   && _depth > 0) _depth--;
        _advance(size);
        return t;
    }

    char _peek(std::size_t count = 0) const {
        if (_lexed + count >= _source.length()) return '\0';
        return _source.at(_lexed + count);
    }

    void _advance(std::size_t count = 1) {
        while (count > 0) {
            if (_peek() == '\n') {
                _column = 1;
                _line++;
            } else {
                _column++;
            }
            _lexed++;
            count--;
        }
    }
    
    void _skipWhitespaces() {
        while (true) {
            const char c = _peek();
            if (c == ' ' || c == '\t') {
                _advance();
            } else if (_depth > 0 && _lexed < _source.length() && _isLineEnd()) {
                _advance();
                if (_peek() == '\n') _advance(); // newline was CRLF
            } else {
                break;
            }
        }
    }

    void _skipCommentedLines() {
        while (true) {
            _skipWhitespaces();
            if (_peek() == '#') {
                _advance();
                while (!_isLineEnd()) _advance();
            } else {
                break;
            }
        }
    }

    bool _isLineEnd(std::size_t offset = 0) const {
        if (_lexed + offset >= _source.length()) return true;
        const char c = _peek(offset);
        return c == '\n' || (c == '\r' && _peek(offset + 1) == '\n');
    }

    static bool _isEscapable(char c) {
        return c == '"' || c == '\\' || c == 'n' || c == 't' || c == 'r';
    }

    static bool _isLetter(char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    }

    static bool _isDigit(char c) {
        return c >= '0' && c <= '9';
    }

    std::size_t _countDigits(std::size_t offset = 0) const {
        std::size_t count = 0;
        while (_isDigit(_peek(count + offset))) count++;
        return count;
    }

    static bool _isNumberJunk(char c) {
        return _isLetter(c) || _isDigit(c) || c == '_' || c == '.';
    }

    static bool _isValidFirstKeyChar(char c) {
        return _isLetter(c) || c == '_';
    }
    
    static bool _isValidKeyChar(char c) {
        return _isLetter(c) || _isDigit(c) || c == '_' || c == '-';
    }

    // Can be a Key or a Bool
    Token _getKeyToken() {
        std::size_t idx = 1; // skip past first char

        while (_isValidKeyChar(_peek(idx))) idx++;
        Token t = _createToken(TokenType::Key, idx);
        if (t.lexeme == "true") t.type = TokenType::Bool;
        if (t.lexeme == "false") t.type = TokenType::Bool;
        return t;
    }

    // Can be an Int, a Float or an Error
    Token _getNumberToken() {
        std::size_t idx = _peek() == '-' ? 1 : 0;

        std::size_t nbDigits = _countDigits(idx);
        if (nbDigits == 0) return _createToken(TokenType::Error, idx, "Expected a digit after '-'");
        idx += nbDigits;

        TokenType type = TokenType::Int;
        if (_peek(idx) == '.') {
            nbDigits = _countDigits(++idx);
            if (nbDigits == 0) return _createToken(TokenType::Error, idx, "Expected a digit after '.' in a number");
            idx += nbDigits;
            type = TokenType::Float;
        }

        if (!_isNumberJunk(_peek(idx))) return _createToken(type, idx);
        while (_isNumberJunk(_peek(idx))) idx++;
        return _createToken(TokenType::Error, idx, "Invalid number");
    }

    // Can be a String or an Error
    Token _getStringToken() {
        std::string_view escapeError;
        std::size_t idx = 1; // skip past opening quote

        while (!_isLineEnd(idx)) {
            const char c = _peek(idx);

            if (c == '"') {
                if (!escapeError.empty()) return _createToken(TokenType::Error, idx + 1, escapeError);
                return _createToken(TokenType::String, idx + 1); // include the closing quote
            }

            if (c != '\\') {
                idx++;
                continue;
            }

            if (_isLineEnd(idx + 1)) {
                idx++;
                continue;
            }

            if (!_isEscapable(_peek(idx + 1)) && escapeError.empty()) escapeError = "Unknown escape sequence";
            idx += 2;
        }

        return _createToken(TokenType::Error, idx, "Unterminated string");
    }

};

} // namespace cord

// ---- parser.hpp ----

namespace cord {

/**
 * @brief The parsed tree, and the problems found while building it.
 *
 * With errors, the tree only holds the entries that parsed. It is not meant to be bound.
 */
struct ParseResult {
    Object tree;
    std::vector<Diagnostic> diagnostics;
};

/**
 * @brief Builds the untyped tree of a config. See docs/grammar.md, section 2.
 *
 * Does not own the source: it must outlive the parser. The result does not depend on it.
 */
class Parser {
public:
    explicit Parser(std::string_view source) : _lexer(source), _current(_lexer.next()), _result{} {}

    /**
     * @brief Parses the whole source, resuming at the next line after an error.
     *
     * Stops if the entry right after a failed one fails too.
     */
    ParseResult parse() {
        bool in_recovery = false;
        while (_current.type != TokenType::Eof) {
            if (_current.type == TokenType::Newline) {
                _advance();
                continue;
            }
            if (_parseLine()) {
                in_recovery = false;
                continue;
            }
            if (in_recovery) break;
            in_recovery = true;
            _recover();
        }

        return std::move(_result);
    }

private:
    static constexpr std::size_t MAX_DEPTH = 256;

    Lexer _lexer;
    Token _current;
    ParseResult _result;
    std::size_t _depth = 0;

    void _advance() {
        _current = _lexer.next();
    }

    [[nodiscard]] bool _expect(TokenType type, std::string_view expected) {
        if (_current.type != type) {
            _pushExpected(expected);
            return false;
        }
        _advance();
        return true;
    }

    static Span _spanOf(const Token& t) {
        return {t.line, t.column, t.line, t.column + t.lexeme.size()};
    }

    void _pushDiagnostic(const Token& at, std::string message) {
        _result.diagnostics.push_back(Diagnostic {
            .severity = Severity::Error,
            .span = _spanOf(at),
            .path = {},
            .message = std::move(message),
        });
    }

    // A lexer error token already says what is wrong, more precisely than "expected".
    void _pushExpected(std::string_view expected) {
        if (_current.type == TokenType::Error) {
            _pushDiagnostic(_current, std::string{_current.message} + ": " + _describe(_current));
            return;
        }
        _pushDiagnostic(_current, "Expected " + std::string{expected} + ", got: " + _describe(_current));
    }

    static std::string _describe(const Token& token) {
        switch (token.type) {
            case TokenType::Eof: return "end of file";
            case TokenType::Newline: return "end of line";
            default: return "'" + std::string{token.lexeme} + "'";
        }
    }

    std::string _treatLexeme(std::string_view sv) {
        sv.remove_prefix(1);
        sv.remove_suffix(1);

        std::string decoded;
        decoded.reserve(sv.size());
        for (std::size_t i = 0; i < sv.size(); i++) {
            if (sv[i] != '\\') {
                decoded += sv[i];
                continue;
            }
            switch (sv[++i]) {
                case 'n': decoded += '\n'; break;
                case 't': decoded += '\t'; break;
                case 'r': decoded += '\r'; break;
                default: decoded += sv[i]; break;
            }
        }
        return decoded;
    }

    // seeks to the next Newline or Eof for best effort recovery
    void _recover() {
        while (_current.type != TokenType::Newline && _current.type != TokenType::Eof)
            _advance();
    }

    // A valid entry stays in the tree even if garbage follows it, but the line still counts as failed.
    bool _parseLine() {
        auto entry = _parseEntry();
        if (!entry) return false;
        _result.tree.push_back(std::move(*entry));

        if (_current.type == TokenType::Newline || _current.type == TokenType::Eof) return true;
        _pushExpected("a new line after a value");
        return false;
    }

    std::optional<Entry> _parseEntry() {
        const Token key = _current;
        if (!_expect(TokenType::Key, "a key")) return std::nullopt;
        if (!_expect(TokenType::Equals, "an equal sign ('=')")) return std::nullopt;

        auto value = _parseValue();
        if (!value) return std::nullopt;
        return Entry {
            .key = std::string{key.lexeme},
            .value = std::move(*value),
            .key_span = _spanOf(key),
        };
    }

    std::optional<Node> _parseValue() {
        Node node{};

        switch (_current.type) {
            case TokenType::Bool:   node.value = Bool{_current.lexeme == "true"}; break;
            case TokenType::Int:    node.value = Int{std::string{_current.lexeme}}; break;
            case TokenType::Float:  node.value = Float{std::string{_current.lexeme}}; break;
            case TokenType::String: node.value = String{_treatLexeme(_current.lexeme)}; break;
            case TokenType::LBracket:
            case TokenType::LBrace:
                return _parseNested();
            default:
                _pushExpected("a value");
                return std::nullopt;
        }
        node.span = _spanOf(_current);
        _advance();
        return node;
    }

    // Bounds the recursion, so a deeply nested config is an error and not a stack overflow.
    std::optional<Node> _parseNested() {
        if (_depth == MAX_DEPTH) {
            _pushDiagnostic(_current, "Nested too deep, the limit is " + std::to_string(MAX_DEPTH) + " levels");
            return std::nullopt;
        }

        _depth++;
        auto node = _current.type == TokenType::LBracket ? _parseArray() : _parseObject();
        _depth--;
        return node;
    }

    std::optional<Node> _parseArray() {
        const Token opener = _current;
        _advance();

        Array arr{};
        while (true) {
            if (_current.type == TokenType::RBracket) {
                const Token closer = _current;
                _advance();
                return Node{std::move(arr), {opener.line, opener.column, closer.line, closer.column + 1}};
            }
            if (_current.type == TokenType::Eof) {
                _pushDiagnostic(opener, "Reached end of file before a closing ']'");
                break;
            }

            auto value = _parseValue();
            if (!value) break;
            arr.push_back(std::move(*value));

            if (_current.type == TokenType::Comma) {
                _advance();
            } else if (_current.type != TokenType::RBracket && _current.type != TokenType::Eof) {
                _pushExpected("',' or ']'");
                break;
            }
        }

        return std::nullopt;
    }

    std::optional<Node> _parseObject() {
        const Token opener = _current;
        _advance();

        Object obj{};
        while (true) {
            if (_current.type == TokenType::RBrace) {
                const Token closer = _current;
                _advance();
                return Node{std::move(obj), {opener.line, opener.column, closer.line, closer.column + 1}};
            }
            if (_current.type == TokenType::Eof) {
                _pushDiagnostic(opener, "Reached end of file before a closing '}'");
                break;
            }

            auto entry = _parseEntry();
            if (!entry) break;
            obj.push_back(std::move(*entry));

            if (_current.type == TokenType::Comma) {
                _advance();
            } else if (_current.type != TokenType::RBrace && _current.type != TokenType::Eof) {
                _pushExpected("',' or '}'");
                break;
            }
        }

        return std::nullopt;
    }
};

} // namespace cord

// ---- overloaded.hpp ----

namespace cord {

/**
 * @brief Merges several lambdas into one overload set, mainly for std::visit.
 */
template <class... Ts>
struct overloaded : Ts... {
    using Ts::operator()...;
};

} // namespace cord

// ---- printer.hpp ----

namespace cord {

/**
 * @brief Turns a tree back into config text that parses to the same tree.
 *
 * One top-level entry per line. An array or object stays on one line when it holds only
 * scalars and fits in maxInlineWidth, otherwise it opens one element per line, indented,
 * with a trailing comma.
 */
class Printer {
public:
    static constexpr std::size_t maxInlineWidth = 80;
    static constexpr std::string_view indent = "    ";

    explicit Printer(const Object& tree) : _tree(tree) {}

    /** @brief The whole config, ending with a newline unless the tree is empty. */
    std::string print() {
        _out.clear();
        _depth = 0;
        for (const Entry& entry : _tree) {
            _printEntry(entry);
            _out += '\n';
        }
        return _out;
    }

private:
    const Object& _tree;
    std::string _out;
    std::size_t _depth = 0;

    void _printEntry(const Entry& entry) {
        _out += entry.key;
        _out += " = ";
        _printNode(entry.value);
    }

    void _printNode(const Node& node) {
        if (_fitsInline(node)) {
            _out += _inline(node);
            return;
        }
        std::visit(overloaded{
            [this](const Array& array) { _printArray(array); },
            [this](const Object& object) { _printObject(object); },
            [](const auto&) {}, // scalars always fit inline
        }, node.value);
    }

    void _printArray(const Array& array) {
        _out += "[\n";
        _depth++;
        for (const Node& element : array) {
            _printIndent();
            _printNode(element);
            _out += ",\n";
        }
        _depth--;
        _printIndent();
        _out += ']';
    }

    void _printObject(const Object& object) {
        _out += "{\n";
        _depth++;
        for (const Entry& entry : object) {
            _printIndent();
            _printEntry(entry);
            _out += ",\n";
        }
        _depth--;
        _printIndent();
        _out += '}';
    }

    void _printIndent() {
        for (std::size_t i = 0; i < _depth; i++) _out += indent;
    }

    // Counts the indent too, so a deep array goes multi-line sooner than a top-level one.
    bool _fitsInline(const Node& node) const {
        if (!_isContainer(node)) return true;
        if (!_holdsOnlyScalars(node)) return false;
        return _depth * indent.size() + _inline(node).size() <= maxInlineWidth;
    }

    static bool _isContainer(const Node& node) {
        return std::holds_alternative<Array>(node.value) || std::holds_alternative<Object>(node.value);
    }

    static bool _holdsOnlyScalars(const Node& node) {
        if (const auto* array = std::get_if<Array>(&node.value)) {
            for (const Node& element : *array)
                if (_isContainer(element)) return false;
        }
        if (const auto* object = std::get_if<Object>(&node.value)) {
            for (const Entry& entry : *object)
                if (_isContainer(entry.value)) return false;
        }
        return true;
    }

    static std::string _inline(const Node& node) {
        return std::visit(overloaded{
            [](const Bool& value) -> std::string { return value.value ? "true" : "false"; },
            [](const Int& value) -> std::string { return value.text; },
            [](const Float& value) -> std::string { return value.text; },
            [](const String& value) -> std::string { return _quote(value.value); },
            [](const Array& array) -> std::string {
                std::string result = "[";
                for (std::size_t i = 0; i < array.size(); i++) {
                    if (i > 0) result += ", ";
                    result += _inline(array[i]);
                }
                return result + "]";
            },
            [](const Object& object) -> std::string {
                if (object.empty()) return "{}";
                std::string result = "{ ";
                for (std::size_t i = 0; i < object.size(); i++) {
                    if (i > 0) result += ", ";
                    result += object[i].key + " = " + _inline(object[i].value);
                }
                return result + " }";
            },
        }, node.value);
    }

    // The reverse of the lexer's escapes: \" \\ \n \t \r.
    static std::string _quote(std::string_view text) {
        std::string result = "\"";
        for (const char c : text) {
            switch (c) {
                case '"': result += "\\\""; break;
                case '\\': result += "\\\\"; break;
                case '\n': result += "\\n"; break;
                case '\t': result += "\\t"; break;
                case '\r': result += "\\r"; break;
                default: result += c;
            }
        }
        return result + "\"";
    }
};

} // namespace cord

// ---- assert.hpp ----

// For mistakes in the code using cord, found when it runs: a describe() with a bad key, for example.
// Like assert: in a debug build it prints what's wrong and where, then aborts. In a release build
// (NDEBUG defined) the check isn't even compiled. Nothing from cord in here, so any file can include it.

namespace cord {

/** @brief Prints `file:line: [CORD] message` for the programmer, then aborts. Used by CORD_ASSERT. */
[[noreturn]] inline void failAssert(const std::source_location& where, const std::string& message) {
    std::cerr << where.file_name() << ":" << where.line() << ": [CORD] " << message << std::endl;
    std::abort();
}

} // namespace cord

// The message is only built when the condition fails, so it can be a string built on the fly.
#ifdef NDEBUG
#define CORD_ASSERT(condition, where, message) ((void)0)
#else
#define CORD_ASSERT(condition, where, message) ((condition) ? (void)0 : ::cord::failAssert((where), (message)))
#endif

// ---- checks.hpp ----

namespace cord {

// A number as people write it: the shortest text that reads back to the same value, so 0.5 and not
// 0.500000. An exponent is fine here (1e+20), it's only for messages.
template <class N>
std::string numberText(N number) {
    char buffer[64];
    const auto [end, ec] = std::to_chars(buffer, buffer + sizeof(buffer), number);
    return ec == std::errc() ? std::string(buffer, end) : "?";
}

// A value as people read it in a message: a string in quotes, a number as numberText() writes it.
template <class X>
std::string valueText(const X& value) {
    if constexpr (std::convertible_to<const X&, std::string_view>)
        return "\"" + std::string(std::string_view(value)) + "\"";
    else
        return numberText(value);
}

/**
 * @brief A check that the value is at least bound: `.check(cord::min(1))`, or `.min(1)` on the member.
 *
 * On a number it bounds the value. On a std::string it bounds the length, counted in bytes like the
 * columns of a diagnostic (so "é" is 2 long), and on a std::vector the number of elements.
 * @return A callable for check(): an empty string if the value passes, else the error message.
 */
template <class B>
auto min(B bound) {
    return [bound]<class V>(const V& value) -> std::string {
        constexpr bool sized = std::same_as<V, std::string> || is_vector<V>;
        constexpr bool supported = sized || Number<V>;
        constexpr bool bound_fits = sized ? Integer<B> : Number<B>;
        static_assert(supported, CORD_COMPILE_ERROR(
            "min() works on numbers, strings (their length) and vectors (their size),\n"
            "not on this member's type."));
        static_assert(!supported || bound_fits, CORD_COMPILE_ERROR(
            "min()'s bound doesn't fit this member: a number needs a number, a string or a vector\n"
            "needs a whole number for its length or size, e.g. min(3)."));
        if constexpr (!supported || !bound_fits) return ""; // already reported above
        else {
            // Each kind of value fills in what the message needs, so the message is written once
            bool below = false;
            std::string got;
            std::string verb = "be";
            std::string unit;
            if constexpr (std::same_as<V, std::string> || is_vector<V>) {
                below = std::cmp_less(value.size(), bound); // size() is unsigned
                got = numberText(value.size());
                verb = "have";
                unit = std::same_as<V, std::string> ? " character" : " element";
                if (bound != 1) unit += "s";
            } else if constexpr (Integer<B> && Integer<V>) {
                below = std::cmp_less(value, bound); // -1 vs an unsigned 0 compares right, unlike <
                got = numberText(value);
            } else {
                below = value < bound;
                got = numberText(value);
            }

            if (!below) return "";
            return "Must " + verb + " at least " + numberText(bound) + unit + ", got " + got;
        }
    };
}

/**
 * @brief A check that the value is at most bound: `.check(cord::max(65535))`, or `.max(65535)` on the member.
 *
 * Same rules as min(): a number is bounded itself, a std::string by its length in bytes, a std::vector by
 * its number of elements.
 * @return A callable for check(): an empty string if the value passes, else the error message.
 */
template <class B>
auto max(B bound) {
    return [bound]<class V>(const V& value) -> std::string {
        constexpr bool sized = std::same_as<V, std::string> || is_vector<V>;
        constexpr bool supported = sized || Number<V>;
        constexpr bool bound_fits = sized ? Integer<B> : Number<B>;
        static_assert(supported, CORD_COMPILE_ERROR(
            "max() works on numbers, strings (their length) and vectors (their size),\n"
            "not on this member's type."));
        static_assert(!supported || bound_fits, CORD_COMPILE_ERROR(
            "max()'s bound doesn't fit this member: a number needs a number, a string or a vector\n"
            "needs a whole number for its length or size, e.g. max(3)."));
        if constexpr (!supported || !bound_fits) return ""; // already reported above
        else {
            // Each kind of value fills in what the message needs, so the message is written once
            bool above = false;
            std::string got;
            std::string verb = "be";
            std::string unit;
            if constexpr (std::same_as<V, std::string> || is_vector<V>) {
                above = std::cmp_greater(value.size(), bound); // size() is unsigned
                got = numberText(value.size());
                verb = "have";
                unit = std::same_as<V, std::string> ? " character" : " element";
                if (bound != 1) unit += "s";
            } else if constexpr (Integer<B> && Integer<V>) {
                above = std::cmp_greater(value, bound); // -1 vs an unsigned 0 compares right, unlike >
                got = numberText(value);
            } else {
                above = value > bound;
                got = numberText(value);
            }

            if (!above) return "";
            return "Must " + verb + " at most " + numberText(bound) + unit + ", got " + got;
        }
    };
}

// What an empty {} becomes in a call to oneOf(): it can't deduce a list type, but it can build an empty
// struct. A list with elements can't, so only {} picks the overloads taking this.
struct NoChoices {};

// Never compiles, to say what's wrong with oneOf({}) instead of "no matching function"
template <class Never = void>
auto oneOf(NoChoices) {
    static_assert(never<Never>, CORD_COMPILE_ERROR(
        "oneOf({}) has no choices: no value could ever pass.\n"
        "List the allowed values, e.g. oneOf({\"easy\", \"hard\"})."));
    return [](const auto&) -> std::string { return ""; };
}

/**
 * @brief A check that the value is one of the choices: `.check(cord::oneOf({"easy", "hard"}))`, or
 * `.oneOf({"easy", "hard"})` on the member.
 *
 * Works on strings, integers and floats. An empty list is a compile error.
 * @return A callable for check(): an empty string if the value passes, else the error message.
 */
template <class E>
auto oneOf(std::initializer_list<E> choices) {
    // Copied into a vector: an initializer_list only points to a temporary array, which is gone
    // once the describe() line ends, long before the check runs
    return [choices = std::vector<E>(choices)]<class V>(const V& value) -> std::string {
        constexpr bool text = std::same_as<V, std::string>;
        constexpr bool supported = text || Number<V>;
        constexpr bool choices_fit = text ? std::convertible_to<const E&, std::string_view> : Number<E>;
        static_assert(supported, CORD_COMPILE_ERROR(
            "oneOf() works on strings and numbers, not on this member's type."));
        static_assert(!supported || choices_fit, CORD_COMPILE_ERROR(
            "oneOf()'s choices don't fit this member: a string needs strings, a number needs numbers."));
        if constexpr (!supported || !choices_fit) return ""; // already reported above
        else {
            for (const E& choice : choices) {
                if constexpr (Integer<E> && Integer<V>) {
                    if (std::cmp_equal(value, choice)) return ""; // -1 vs an unsigned value, like min()
                } else {
                    if (value == choice) return "";
                }
            }

            std::string list;
            for (const E& choice : choices) list += (list.empty() ? "" : ", ") + valueText(choice);
            return "Must be one of " + list + ", got " + valueText(value);
        }
    };
}

/**
 * @brief What cord::each() returns. A named type and not a lambda: that's how an Each inside another one
 * is recognized, so that its failures each get the outer index too, see items().
 */
template <class F>
struct Each {
    F check;

    /** @brief One message per failing element, each starting with its index path. */
    template <class V>
    std::vector<std::string> items(const std::vector<V>& values) const {
        std::vector<std::string> failures;
        for (std::size_t i = 0; i < values.size(); i++) {
            const std::string index = "[" + std::to_string(i) + "]";
            // A nested Each hands over its failures one by one, so each gets this index too. Joined
            // into one string, only the first would.
            if constexpr (requires { check.items(values[i]); }) {
                for (const std::string& failure : check.items(values[i])) failures.push_back(index + failure);
            } else {
                const std::string failure = check(values[i]);
                if (!failure.empty()) failures.push_back(index + " " + failure);
            }
        }
        return failures;
    }

    /** @brief The check itself, as check() calls it: every failure, joined by "; ". */
    template <class V>
    std::string operator()(const V& values) const {
        // Takes any V to say what's wrong, instead of "no match for call" on a value that isn't a vector
        static_assert(is_vector<V>, CORD_COMPILE_ERROR(
            "each() works on vectors: it runs a check on every element.\n"
            "For a single value, use the check directly, e.g. .min(1) instead of .each(cord::min(1))."));
        if constexpr (!is_vector<V>) return ""; // already reported above
        else {
            std::string joined = "";
            for (const std::string& failure : items(values)) {
                if (!joined.empty()) joined += "; ";
                joined += failure;
            }
            return joined;
        }
    }
};

/**
 * @brief A check applied to every element of a vector: `.check(cord::each(cord::min(1)))`, or
 * `.each(cord::min(1))` on the member. Takes any check, built-in or your own.
 *
 * Every failing element is reported in one error, after its index: `[1] Must be at least 1, got 0; [3] ...`.
 * Nests for vectors of vectors, `cord::each(cord::each(cord::min(0)))`, with the full index: `[2][1] ...`.
 * @return A callable for check(): an empty string if every element passes, else the error message.
 */
template <class F>
auto each(F check) {
    return Each<F>{check};
}

} // namespace cord

// ---- struct.hpp ----

namespace cord {

/**
 * @brief What happens when a member's key is absent from the config.
 *
 * Unless it is an error, the member keeps its initializer: the config just has nothing to put there.
 */
enum class Presence {
    Plain,      ///< Warns.
    Optional,   ///< Silent: a std::optional member, absent means empty.
    Required,   ///< Error: the config is invalid.
    Defaulted,  ///< Silent: the initializer is the expected value.
};

/**
 * @brief One key of a struct, with its member's type hidden so all keys fit in one vector.
 */
template <class T>
struct MemberBase {
    virtual ~MemberBase() = default;

    /** @brief Converts the node into this member of out. Same contract as Converter::read. */
    virtual bool read(const Node& node, T& out, Context& ctx) const = 0;

    virtual bool write(const T& in, Object& out, Context& ctx) const = 0;

    std::string key;
    Presence presence = Presence::Plain;
};

/**
 * @brief A key bound to a member of type M.
 */
template <class T, Convertible M>
struct Member : MemberBase<T> {
    bool read(const Node& node, T& out, Context& ctx) const override {
        bool ok = Converter<M>::read(node, out.*field, ctx);
        if (!ok) return false;
        for (const auto& fn : checks_fns) {
            std::string msg = fn(_checked(out.*field));
            if (!msg.empty()) {
                ok = false;
                ctx.error(node, msg);
            }
        }
        return ok;
    }
    
    bool write(const T& in, Object& out, Context& ctx) const override {
        const M& value = in.*field;
        if constexpr (is_optional<M>) {
            if (!value.has_value()) return true; // absent optional: no key at all
        }
        bool ok = true;
        for (const auto& fn : checks_fns) {
            std::string msg = fn(_checked(value));
            if (!msg.empty()) {
                ctx.error(msg);
                ok = false;
            }
        }
        if (!ok) return false;
        Node node;
        if (!Converter<M>::write(value, node, ctx)) return false;
        out.push_back(Entry{.key = this->key, .value = std::move(node)});
        return true;
    }

    M T::* field = nullptr;
    std::vector<std::function<std::string(const checked_t<M>&)>> checks_fns = {};

private:
    // What the checks look at: the value itself, or the one inside a std::optional, which must not be empty.
    static const checked_t<M>& _checked(const M& value) {
        if constexpr (is_optional<M>)
            return *value;
        else
            return value;
    }
};

/**
 * @brief What Struct::add returns, to chain modifiers on: `s.add("port", &Config::port).required()`.
 *
 * P is the member's presence so far. Each modifier that changes it returns a handle of another type,
 * so two that contradict each other don't compile.
 */
// Points to the Member owned by the Struct, so it must not outlive it. The member has its presence too,
// because Struct::read only sees a MemberBase: P is for the compiler, the stored one for reading.
template <class T, Convertible M, Presence P>
class MemberHandle {
public:
    // This is a cord internal constructor
    explicit MemberHandle(Member<T, M>* member) : _member(member) {}

    /**
     * @brief Makes an absent key an error, instead of a warning.
     *
     * Only checked when the struct holding this member is read: if its own key is absent, nothing
     * inside it is required. Mark that key required too to enforce both.
     */
    MemberHandle<T, M, Presence::Required> required() {
        static_assert(P != Presence::Optional, CORD_COMPILE_ERROR(
            "A std::optional member can't be required(): its type already says the key may be absent.\n"
            "Remove .required(), or make the member a plain type instead of a std::optional."));
        static_assert(P != Presence::Defaulted, CORD_COMPILE_ERROR(
            "A member can't be both required() and defaulted(): one says the key must be there,\n"
            "the other that it may be absent. Keep only one of them."));
        _member->presence = Presence::Required;
        return MemberHandle<T, M, Presence::Required>(_member);
    }

    /**
     * @brief Makes an absent key silent: the member keeps its initializer, with no warning.
     *
     * For a member whose initializer is a good value, so that leaving its key out is expected.
     */
    MemberHandle<T, M, Presence::Defaulted> defaulted() {
        static_assert(P != Presence::Optional, CORD_COMPILE_ERROR(
            "A std::optional member can't be defaulted(): it is already silent when its key is absent.\n"
            "Remove .defaulted(), the std::optional is enough."));
        static_assert(P != Presence::Required, CORD_COMPILE_ERROR(
            "A member can't be both required() and defaulted(): one says the key must be there,\n"
            "the other that it may be absent. Keep only one of them."));
        _member->presence = Presence::Defaulted;
        return MemberHandle<T, M, Presence::Defaulted>(_member);
    }

    /**
     * @brief Adds a check of your own: it returns an empty string if the value is fine, else the error message.
     *
     * Runs after the value was read successfully, and before it is written. Each failed check is an
     * error at the value. On a std::optional, it receives the value inside, and only runs when there is one.
     * Never runs on an absent key: the initializer is kept as it is.
     *
     * `s.add("port", &Config::port).check([](const int& port) { return port > 0 ? "" : "Must be positive"; })`
     */
    MemberHandle<T, M, P> check(std::function<std::string(const checked_t<M>&)> check) {
        _member->checks_fns.push_back(std::move(check));
        return *this;
    }

    /**
     * @brief Checks the value is at least bound: a number itself, a string's length, a vector's size.
     *
     * Same as check(cord::min(bound)), see cord::min for the details.
     */
    template <class B>
    MemberHandle<T, M, P> min(B bound) {
        return check(cord::min(bound));
    }

    /**
     * @brief Checks the value is at most bound: a number itself, a string's length, a vector's size.
     *
     * Same as check(cord::max(bound)), see cord::max for the details.
     */
    template <class B>
    MemberHandle<T, M, P> max(B bound) {
        return check(cord::max(bound));
    }

    /**
     * @brief Checks the value is one of the choices: `.oneOf({"easy", "normal", "hard"})`.
     *
     * Same as check(cord::oneOf(choices)), see cord::oneOf for the details.
     */
    template <class E>
    MemberHandle<T, M, P> oneOf(std::initializer_list<E> choices) {
        return check(cord::oneOf(choices));
    }

    // Only an empty {} lands here, see NoChoices
    template <class Never = void>
    MemberHandle<T, M, P> oneOf(NoChoices) {
        static_assert(never<Never>, CORD_COMPILE_ERROR(
            "oneOf({}) has no choices: no value could ever pass.\n"
            "List the allowed values, e.g. oneOf({\"easy\", \"hard\"})."));
        return *this;
    }

    /**
     * @brief Runs a check on every element of a vector: `.each(cord::min(1))`.
     *
     * Same as check(cord::each(elem_check)), see cord::each for the details.
     */
    template <class F>
    MemberHandle<T, M, P> each(F elem_check) {
        return check(cord::each(elem_check));
    }

private:
    Member<T, M>* _member;
};

/**
 * @brief The keys of a struct, filled by the user's `describe(cord::Struct<T>&)`.
 *
 * Only describes the shape: it holds nothing about a read in progress.
 */
template <class T>
class Struct {
public:
    /**
     * @brief Binds a key to a member. An unsupported member type is a compile error.
     *
     * The key must follow the KEY rule of docs/grammar.md, and not be added twice. Otherwise it could
     * never be read, and writing would make a file that can't be parsed back. In a debug build, a bad
     * key stops the program with the line of this add(), like a failed assert.
     * @return A MemberHandle, to chain modifiers on: `s.add("port", &Config::port).required()`.
     */
    // decltype(auto), not MemberHandle<...>: naming it would reject a bad M before the static_assert below,
    // and hide its message behind "no matching function".
    template <class M>
    decltype(auto) add(std::string_view key, M T::* field,
                       std::source_location where = std::source_location::current()) {
        CORD_ASSERT(!key.empty(), where, "A key can't be empty");
        CORD_ASSERT(key != "true" && key != "false", where,
            "\"" + std::string(key) + "\" can't be a key: true and false are values");
        CORD_ASSERT(Lexer::isKey(key), where,
            "\"" + std::string(key) + "\" isn't a valid key: a key starts with a letter or '_', then only has"
            " letters, digits, '_' and '-'. See https://github.com/louisbgl/cord/blob/main/docs/grammar.md#1-lexical-grammar");
        CORD_ASSERT(!_hasMember(key), where, "\"" + std::string(key) + "\" is added twice in this struct");

        // A plain bool, or compilers follow the message with a long explanation of the concept.
        constexpr bool convertible = Convertible<M>;
        static_assert(convertible, CORD_COMPILE_ERROR(
            "This member's type can't be read.\n"
            "For a struct, declare its describe(cord::Struct<T>&) before using it.\n"
            "Other supported types: bool, integers, floats, std::string, std::vector, std::optional."));

        // Keeps a bad type from adding more errors after the one above.
        if constexpr (convertible) {
            std::unique_ptr<Member<T, M>> member = std::make_unique<Member<T, M>>();
            auto m_ref = member.get();
            member->key = key;
            member->field = field;
            if constexpr (is_optional<M>)
                member->presence = Presence::Optional;
            _members.push_back(std::move(member));

            if constexpr (is_optional<M>)  return MemberHandle<T, M, Presence::Optional>(m_ref);
            if constexpr (!is_optional<M>) return MemberHandle<T, M, Presence::Plain   >(m_ref);
        }
    }

    // This is a cord internal method
    // Returns false if any member failed, the others are still read and reported. parse<T> then gives no value.
    bool read(const Object& object, T& out, Context& ctx) const {
        _warnAboutEntries(object, ctx);

        bool ok = true;
        for (const auto& member : _members) {
            const Entry* last = _findLast(object, member->key);

            if (last != nullptr) {
                ctx.pushKey(member->key, *last);
                if (!member->read(last->value, out, ctx)) ok = false;
            } else {
                ctx.pushKey(member->key);
                switch (member->presence) {
                    case Presence::Optional: break;
                    case Presence::Defaulted: break;
                    case Presence::Plain:    { ctx.warning("Absent key, keeping its default"); break; }
                    case Presence::Required: { ctx.error("Required key is absent"); ok = false; break; }
                }
            }
            ctx.popPath();
        }
        return ok;
    }

    // This is a cord internal method
    bool write(const T& in, Object& out, Context& ctx) const {
        bool ok = true;
        for (const auto& member : _members) {
            ctx.pushKey(member->key);
            if (!member->write(in, out, ctx)) ok = false;
            ctx.popPath();
        }
        return ok;
    }

private:
    std::vector<std::unique_ptr<MemberBase<T>>> _members;

    void _warnAboutEntries(const Object& object, Context& ctx) const {
        std::unordered_set<std::string_view> seen;
        for (const Entry& entry : object) {
            ctx.pushKey(entry.key);
            if (!_hasMember(entry.key)) ctx.warning(entry.key_span, "Unknown key, skipped");
            else if (!seen.insert(entry.key).second) ctx.warning(entry.key_span, "Duplicate key, the last one wins");
            ctx.popPath();
        }
    }

    bool _hasMember(std::string_view key) const {
        for (const auto& member : _members) {
            if (member->key == key) return true;
        }
        return false;
    }

    static const Entry* _findLast(const Object& object, std::string_view key) {
        const Entry* last = nullptr;
        for (const Entry& entry : object) {
            if (entry.key == key) last = &entry;
        }
        return last;
    }
};

} // namespace cord

// ---- cord.hpp ----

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
