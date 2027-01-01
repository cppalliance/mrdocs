//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_BUILDPOLYMORPHIC_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_BUILDPOLYMORPHIC_HPP

#include "assignFromDom.hpp"
#include <mrdocs/Dom.hpp>
#include <mrdocs/Metadata/Symbol/SymbolID.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/Error/Expected.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <concepts>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace mrdocs::detail::described_write {

/*  Satisfied for a class that a script can make: from nothing, or from the ID of a symbol.

    A script gives the ID as the `id` field, which is written after the
    symbol is made. The abstract `Symbol` is not constructible.
*/
template <typename Derived>
concept ScriptConstructible =
    std::is_default_constructible_v<Derived> ||
    std::is_constructible_v<Derived, SymbolID const&>;

/*  Return an empty `Derived` for a script to fill.

    A default-constructible type is default-constructed, and a symbol is
    constructed with an invalid ID, which the `id` field of the script
    object then sets.

    @tparam Derived The concrete kind.
    @return The empty value.
*/
template <ScriptConstructible Derived>
Derived
makeForScript()
{
    if constexpr (std::is_default_constructible_v<Derived>)
    {
        return Derived();
    }
    else
    {
        return Derived(SymbolID::invalid);
    }
}

/*  Return the name that a script gives to the kind of `Derived`: `CodeInline` gives `code`.

    It is empty when a script cannot make a `Derived`.
*/
template <typename Derived>
std::string
computeKindKebabName()
{
    if constexpr (!ScriptConstructible<Derived>)
    {
        return {};
    }
    else
    {
        Derived const instance = makeForScript<Derived>();
        using KindType = std::decay_t<decltype(instance.Kind)>;
        if constexpr (describe::has_describe_enumerators<KindType>::value)
        {
            std::string result;
            describe::for_each(
                describe::describe_enumerators<KindType>{},
                [&](auto enumDesc)
                {
                    if (!result.empty())
                    {
                        return;
                    }
                    if (enumDesc.value == instance.Kind)
                    {
                        result = toKebabCase(enumDesc.name);
                    }
                });
            return result;
        }
        else if constexpr (requires { toString(instance.Kind); })
        {
            return std::string(toString(instance.Kind));
        }
        else
        {
            return {};
        }
    }
}

/*  Return whether a text is the name that a script gives to the kind of `Derived`.

    `code` is the one of `CodeInline`.
*/
template <typename Derived>
bool
isKindKebabName(std::string_view name)
{
    static std::string const cached = computeKindKebabName<Derived>();
    return !cached.empty() && cached == name;
}

/*  Assign the fields of a DOM object to an object of a derived class.

    With `struct text { std::string Literal; };`, the object
    `{ kind: "text", literal: "a" }` assigns `Literal`. The key `kind` chose
    the class already, and any other key that names no member is an error.
*/
template <typename Derived>
Expected<void>
applyDerivedFields(
    Derived& instance,
    dom::Object const& obj,
    std::string_view fieldName,
    std::string_view kindStr)
{
    Expected<void> result;
    obj.visit(
        [&](dom::String key, dom::Value value) -> bool
        {
            if (key == "kind") { return true; }
            std::optional<Expected<void>> outcome =
                trySetMember<Derived>(instance, key, value);
            if (!outcome.has_value())
            {
                result = Unexpected(formatError(
                    "field '{}': unknown sub-field '{}' for kind '{}'",
                    fieldName, key, kindStr));
                return false;
            }
            if (!outcome.value())
            {
                result = Unexpected(outcome.value().error());
                return false;
            }
            return true;
        });
    return result;
}

/*  Build a derived object from a DOM object, and pass it to `place`.

    It is an error when a script cannot make a `Derived`.
*/
template <typename Poly, typename Derived, typename Place>
Expected<void>
tryBuildDerived(
    dom::Object const& obj,
    std::string_view fieldName,
    std::string_view kindStr,
    Place& place)
{
    if constexpr (ScriptConstructible<Derived>)
    {
        Derived instance = makeForScript<Derived>();
        Expected<void> r = applyDerivedFields<Derived>(
            instance, obj, fieldName, kindStr);
        if (!r) { return Unexpected(r.error()); }
        place(Poly(std::in_place_type<Derived>, std::move(instance)));
        return {};
    }
    else
    {
        return Unexpected(formatError(
            "field '{}': derived kind '{}' cannot be built by a script",
            fieldName, kindStr));
    }
}

/*  Build a polymorphic object from a DOM value, and pass it to `place`.

    For a `Polymorphic<Inline>`, the object `{ kind: "code", children: [] }`
    builds a `CodeInline`, since `code` is the name of its kind. The string
    `"a"` builds a `TextInline`.

    @param src The DOM value.
    @param fieldName The name of the field, for the errors.
    @param place The function that takes the new object, called once unless
    there is an error.
*/
template <typename Poly, typename Place>
Expected<void>
buildPolymorphic(
    dom::Value const& src, std::string_view fieldName, Place&& place)
{
    using Base = typename Poly::value_type;

    // A bare string is shorthand for "the text kind, with the string
    // as its sole content". The convention is one specific derived
    // class with the kebab-name `text` as its kind: for an `Inline`
    // base that lands on `TextInline`, for any other base it must
    // expose the same kind name. Without it, a string source has no
    // unambiguous derived class to target and is rejected.
    if (src.isString())
    {
        if constexpr (!describe::has_derived<Base>)
        {
            return Unexpected(formatError(
                "field '{}' is a polymorphic base with no described derived classes",
                fieldName));
        }
        else
        {
            Expected<void> result = Unexpected(formatError(
                "field '{}': no derived class of kind 'text' to accept a "
                "bare string", fieldName));
            bool matched = false;
            describe::for_each(
                describe::describe_derived<Base>{},
                [&](auto descriptor)
                {
                    if (matched) { return; }
                    using Descriptor = std::decay_t<decltype(descriptor)>;
                    using Derived = typename Descriptor::type;
                    if (!isKindKebabName<Derived>("text")) { return; }
                    matched = true;
                    if constexpr (std::is_constructible_v<
                        Derived, std::string_view>)
                    {
                        Derived instance{std::string_view(src.getString())};
                        place(Poly(std::in_place_type<Derived>,
                            std::move(instance)));
                        result = {};
                    }
                    else
                    {
                        result = Unexpected(formatError(
                            "field '{}': 'text' kind is not "
                            "constructible from a string", fieldName));
                    }
                });
            return result;
        }
    }

    if (!src.isObject())
    {
        return Unexpected(formatError(
            "field '{}' expects an object describing a polymorphic value",
            fieldName));
    }
    dom::Object const obj = src.getObject();
    dom::Value kindV = obj.get("kind");
    if (!kindV.isString())
    {
        return Unexpected(formatError(
            "field '{}' expects an object with a string `kind` field",
            fieldName));
    }
    std::string_view const kindStr = kindV.getString();

    if constexpr (!describe::has_derived<Base>)
    {
        return Unexpected(formatError(
            "field '{}' is a polymorphic base with no described derived classes",
            fieldName));
    }
    else
    {
        Expected<void> result = Unexpected(formatError(
            "field '{}' has no derived class with kind '{}'",
            fieldName, kindStr));
        bool matched = false;
        describe::for_each(
            describe::describe_derived<Base>{},
            [&](auto descriptor)
            {
                if (matched) { return; }
                using Descriptor = std::decay_t<decltype(descriptor)>;
                using Derived = typename Descriptor::type;
                if (!isKindKebabName<Derived>(kindStr)) { return; }
                matched = true;
                result = tryBuildDerived<Poly, Derived>(
                    obj, fieldName, kindStr, place);
            });
        return result;
    }
}

} // mrdocs::detail::described_write

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_BUILDPOLYMORPHIC_HPP
