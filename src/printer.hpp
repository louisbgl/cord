#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <variant>

#include "node.hpp"
#include "overloaded.hpp"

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
