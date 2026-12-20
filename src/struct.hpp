#pragma once

#include <functional>
#include <initializer_list>
#include <memory>
#include <source_location>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "assert.hpp"
#include "checks.hpp"
#include "compile_error.hpp"
#include "context.hpp"
#include "converter.hpp"
#include "lexer.hpp"
#include "node.hpp"
#include "traits.hpp"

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
