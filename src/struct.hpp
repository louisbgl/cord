#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "context.hpp"
#include "converter.hpp"
#include "node.hpp"

// Makes a static_assert message stand out in the compiler's output. Takes a string literal.
#define CORD_COMPILE_ERROR(message)                                                         \
    "\n\n"                                                                                  \
    "===================================== CORD =====================================\n"    \
    message "\n"                                                                            \
    "================================================================================\n"

namespace cord {

/**
 * @brief What happens when a member's key is absent from the config.
 *
 * In every case the member keeps its initializer, the config just has nothing to put there.
 */
enum class Presence {
    Plain,      ///< Warns.
    Optional,   ///< Silent: a std::optional member, absent means empty.
    // Required,
    // Defaulted,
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

/** @brief Whether T is a std::optional. The standard library has no trait for it. */
template <class T> inline constexpr bool is_optional = false;
template <class T> inline constexpr bool is_optional<std::optional<T>> = true;

/**
 * @brief A key bound to a member of type M.
 */
template <class T, Convertible M>
struct Member : MemberBase<T> {
    bool read(const Node& node, T& out, Context& ctx) const override {
        return Converter<M>::read(node, out.*field, ctx);
    }

    bool write(const T& in, Object& out, Context& ctx) const override {
        const M& value = in.*field;
        if constexpr (is_optional<M>) {
            if (!value.has_value()) return true; // absent optional: no key at all
        }
        Node node;
        if (!Converter<M>::write(value, node, ctx)) return false;
        out.push_back(Entry{.key = this->key, .value = std::move(node)});
        return true;
    }

    M T::* field = nullptr;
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
     */
    template <class M>
    void add(std::string_view key, M T::* field) {
        // TODO(v2.1): check the key follows the grammar's KEY rule (docs/grammar.md), not `true`/`false`,
        // and isn't added twice. A bad key reads as unknown and writes a file that can't be parsed back.

        // A plain bool, or compilers follow the message with a long explanation of the concept.
        constexpr bool convertible = Convertible<M>;
        static_assert(convertible, CORD_COMPILE_ERROR(
            "This member's type can't be read.\n"
            "For a struct, declare its describe(cord::Struct<T>&) before using it.\n"
            "Other supported types: bool, integers, floats, std::string, std::vector, std::optional."));

        // Keeps a bad type from adding more errors after the one above.
        if constexpr (convertible) {
            auto member = std::make_unique<Member<T, M>>();
            member->key = key;
            member->field = field;
            if constexpr (is_optional<M>)
                member->presence = Presence::Optional;
            _members.push_back(std::move(member));
        }
    }

    /**
     * @brief Fills out from an object's entries, reporting problems to the context.
     *
     * An absent key keeps the member's initializer, and warns unless the member is a std::optional.
     * An unknown key warns and is skipped.
     * For a duplicate key the last one wins, and each repeat warns.
     *
     * @return false if a value could not be converted. The others are still read and reported.
     */
    bool read(const Object& object, T& out, Context& ctx) const {
        _warnAboutEntries(object, ctx);

        bool ok = true;
        for (const auto& member : _members) {
            const Entry* last = _findLast(object, member->key);

            if (last == nullptr) {
                ctx.pushKey(member->key);
                if (member->presence != Presence::Optional)
                    ctx.warning("Absent key, keeping its default");
            } else {
                ctx.pushKey(member->key, *last);
                if (!member->read(last->value, out, ctx)) ok = false;
            }
            ctx.popPath();
        }
        return ok;
    }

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
