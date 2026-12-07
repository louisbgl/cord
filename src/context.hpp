#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "diagnostic.hpp"
#include "node.hpp"
#include "span.hpp"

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
