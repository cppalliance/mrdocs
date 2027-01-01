//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_ASSIGNFROMDOM_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_ASSIGNFROMDOM_HPP

#include "normalizeMemberName.hpp"
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Metadata/Symbol/SymbolID.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/Error/Expected.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <mrdocs/Support/TypeTraits/TypeTraits.hpp>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace mrdocs::detail::described_write {

/*  Convert a DOM value to the type of a field, and assign it.

    With `std::vector<bool> flags;`, the array `[true, false]` calls the
    overload for a vector, which calls the one for `bool` with each element.
    The string `"on"` is an error, and `flags` keeps its value:

        field 'flags' contains a type that cannot be built from a bare string

    The overloads are declared here because they call each other. The first
    one is for a type that no other overload takes, and it is always an error.

    @param dest The field.
    @param fieldName The name of the field, for the errors.
    @param src The new value.
*/
template <typename T>
Expected<void>
assignFromDom(T& dest, std::string_view fieldName, dom::Value const& src);

inline
Expected<void>
assignFromDom(
    std::string& dest, std::string_view fieldName, dom::Value const& src);

inline
Expected<void>
assignFromDom(
    bool& dest, std::string_view fieldName, dom::Value const& src);

inline
Expected<void>
assignFromDom(
    SymbolID& dest, std::string_view fieldName, dom::Value const& src);

template <typename T>
    requires (std::is_enum_v<T> && describe::has_describe_enumerators<T>::value)
Expected<void>
assignFromDom(T& dest, std::string_view fieldName, dom::Value const& src);

template <mrdocs::specialization_of<mrdocs::Optional> T>
Expected<void>
assignFromDom(T& dest, std::string_view fieldName, dom::Value const& src);

template <mrdocs::specialization_of<std::vector> T>
Expected<void>
assignFromDom(T& dest, std::string_view fieldName, dom::Value const& src);

template <mrdocs::specialization_of<mrdocs::Polymorphic> T>
Expected<void>
assignFromDom(T& dest, std::string_view fieldName, dom::Value const& src);

template <typename T>
    requires describe::has_describe_members<T>::value
Expected<void>
assignFromDom(T& dest, std::string_view fieldName, dom::Value const& src);

/*  Assign a DOM value to the member of an object that has the name.

    With `struct param { std::string Name; };`, the name `name` assigns
    `Name`, and the name `type` returns nothing. The bases of the class are
    searched after its own members.
*/
template <typename T>
std::optional<Expected<void>>
trySetMember(T& obj, std::string_view fieldName, dom::Value const& src);

// Defined in `buildPolymorphic.hpp`. A field can hold a polymorphic object,
// and that object has fields, so the two headers call each other.
template <typename Poly, typename Place>
Expected<void>
buildPolymorphic(
    dom::Value const& src, std::string_view fieldName, Place&& place);

template <typename T>
Expected<void>
assignFromDom(T&, std::string_view fieldName, dom::Value const&)
{
    return Unexpected(formatError(
        "field '{}' has a type the generic setter cannot yet write",
        fieldName));
}

inline
Expected<void>
assignFromDom(
    std::string& dest, std::string_view fieldName, dom::Value const& src)
{
    if (!src.isString())
    {
        return Unexpected(formatError(
            "field '{}' expects a string", fieldName));
    }
    dest = std::string(src.getString());
    return {};
}

inline
Expected<void>
assignFromDom(
    bool& dest, std::string_view fieldName, dom::Value const& src)
{
    if (!src.isBoolean())
    {
        return Unexpected(formatError(
            "field '{}' expects a boolean", fieldName));
    }
    dest = src.getBool();
    return {};
}

inline
Expected<void>
assignFromDom(
    SymbolID& dest, std::string_view fieldName, dom::Value const& src)
{
    if (!src.isString())
    {
        return Unexpected(formatError(
            "field '{}' expects a base58 SymbolID string",
            fieldName));
    }
    auto const id = fromBase58Str(src.getString());
    if (!id)
    {
        return Unexpected(formatError(
            "field '{}' expects a valid base58 SymbolID, not '{}'",
            fieldName, src.getString()));
    }
    dest = *id;
    return {};
}

template <typename T>
    requires (std::is_enum_v<T> && describe::has_describe_enumerators<T>::value)
Expected<void>
assignFromDom(T& dest, std::string_view fieldName, dom::Value const& src)
{
    if (!src.isString())
    {
        return Unexpected(formatError(
            "field '{}' expects an enumerator name", fieldName));
    }
    std::string_view const candidate = src.getString();
    bool found = false;
    describe::for_each(
        describe::describe_enumerators<T>{},
        [&](auto const& D)
        {
            if (found) { return; }
            if (toKebabCase(D.name) == candidate)
            {
                dest = D.value;
                found = true;
            }
        });
    if (!found)
    {
        return Unexpected(formatError(
            "field '{}' has no enumerator named '{}'",
            fieldName, candidate));
    }
    return {};
}

template <mrdocs::specialization_of<mrdocs::Optional> T>
Expected<void>
assignFromDom(T& dest, std::string_view fieldName, dom::Value const& src)
{
    if (src.isNull())
    {
        dest.reset();
        return {};
    }
    using Inner = std::remove_reference_t<decltype(*dest)>;
    if constexpr (std::is_default_constructible_v<Inner>)
    {
        if (!dest.has_value())
        {
            dest.emplace();
        }
        return assignFromDom(*dest, fieldName, src);
    }
    else
    {
        return Unexpected(formatError(
            "field '{}' wraps a type the generic setter cannot construct "
            "(only `null` is accepted)", fieldName));
    }
}

template <mrdocs::specialization_of<std::vector> T>
Expected<void>
assignFromDom(T& dest, std::string_view fieldName, dom::Value const& src)
{
    using Element = typename T::value_type;

    // A bare string assigned to a vector field is shorthand for
    // "a singleton vector containing that string, built however
    // the element type accepts a string." For `vector<Polymorphic<Inline>>`
    // (typically `children` on inline containers) that gives a one-element
    // sequence with `TextInline{string}`; for `vector<ParamBlock>` and
    // similar named-block sequences it gives one block whose inline
    // content is the string and whose name stays empty.
    if (src.isString())
    {
        T fresh;
        fresh.reserve(1);
        if constexpr (mrdocs::specialization_of<Element, mrdocs::Polymorphic>)
        {
            Expected<void> r = buildPolymorphic<Element>(
                src, fieldName,
                [&](Element&& v) { fresh.push_back(std::move(v)); });
            if (!r) { return Unexpected(r.error()); }
        }
        else if constexpr (std::is_default_constructible_v<Element>
                        && std::is_assignable_v<Element&, std::string_view>)
        {
            Element elem{};
            elem = std::string_view(src.getString());
            fresh.push_back(std::move(elem));
        }
        else
        {
            return Unexpected(formatError(
                "field '{}' contains a type that cannot be built "
                "from a bare string", fieldName));
        }
        dest = std::move(fresh);
        return {};
    }

    if (!src.isArray())
    {
        return Unexpected(formatError(
            "field '{}' expects an array", fieldName));
    }
    dom::Array const arr = src.getArray();
    std::size_t const n = arr.size();
    T fresh;
    fresh.reserve(n);
    if constexpr (mrdocs::specialization_of<Element, mrdocs::Polymorphic>)
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            Expected<void> r = buildPolymorphic<Element>(
                arr.get(i), fieldName,
                [&](Element&& v) { fresh.push_back(std::move(v)); });
            if (!r) { return Unexpected(r.error()); }
        }
    }
    else if constexpr (std::is_default_constructible_v<Element>)
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            Element elem{};
            Expected<void> r = assignFromDom(elem, fieldName, arr.get(i));
            if (!r) { return r; }
            fresh.push_back(std::move(elem));
        }
    }
    else
    {
        return Unexpected(formatError(
            "field '{}' contains a type the generic setter cannot construct",
            fieldName));
    }
    dest = std::move(fresh);
    return {};
}

template <mrdocs::specialization_of<mrdocs::Polymorphic> T>
Expected<void>
assignFromDom(T& dest, std::string_view fieldName, dom::Value const& src)
{
    return buildPolymorphic<T>(
        src, fieldName,
        [&](T&& v) { dest = std::move(v); });
}

template <typename T>
    requires describe::has_describe_members<T>::value
Expected<void>
assignFromDom(T& dest, std::string_view fieldName, dom::Value const& src)
{
    // Described structs that expose `operator=(std::string_view)` (the
    // `InlineContainer`-derived blocks: `BriefBlock`, paragraphs, params,
    // etc.) accept a bare string as shorthand for the single-text-child
    // shape they would otherwise be assembled by hand from an object
    // literal. `sym.doc.brief = "..."` is the natural way to write a
    // brief that is just one sentence.
    if (src.isString())
    {
        if constexpr (std::is_assignable_v<T&, std::string_view>)
        {
            dest = std::string_view(src.getString());
            return {};
        }
        return Unexpected(formatError(
            "field '{}' expects an object (this type is not "
            "string-assignable)", fieldName));
    }
    // An empty Lua table `{}` reaches this point as an empty array, because
    // an empty table is both an empty array and an empty object. This field
    // expects an object, so it is the empty object.
    bool const emptyAsObject = src.isArray() && src.getArray().empty();
    if (!src.isObject() && !emptyAsObject)
    {
        return Unexpected(formatError(
            "field '{}' expects an object", fieldName));
    }
    dom::Object const obj = emptyAsObject ? dom::Object() : src.getObject();
    Expected<void> outerResult;
    obj.visit(
        [&](dom::String key, dom::Value value) -> bool
        {
            std::optional<Expected<void>> inner =
                trySetMember<T>(dest, key, value);
            if (!inner.has_value())
            {
                outerResult = Unexpected(formatError(
                    "field '{}': unknown sub-field '{}'", fieldName, key));
                return false;
            }
            if (!inner.value())
            {
                outerResult = Unexpected(inner.value().error());
                return false;
            }
            return true;
        });
    return outerResult;
}

template <typename T>
std::optional<Expected<void>>
trySetMember(T& obj, std::string_view fieldName, dom::Value const& src)
{
    std::optional<Expected<void>> outcome;
    if constexpr (describe::has_describe_members<T>::value)
    {
        describe::for_each(
            describe::describe_members<T>{},
            [&](auto const& descriptor)
            {
                if (outcome.has_value()) { return; }
                using Descriptor = std::decay_t<decltype(descriptor)>;
                std::string const normalized =
                    dom::detail::normalizeMemberName(Descriptor::name);
                if (normalized != fieldName) { return; }
                outcome = assignFromDom(
                    obj.*Descriptor::pointer, fieldName, src);
            });
    }
    if (outcome.has_value()) { return outcome; }
    if constexpr (describe::has_describe_bases<T>::value)
    {
        describe::for_each(
            describe::describe_bases<T>{},
            [&](auto const& descriptor)
            {
                if (outcome.has_value()) { return; }
                using BaseType =
                    typename std::decay_t<decltype(descriptor)>::type;
                outcome = trySetMember<BaseType>(
                    static_cast<BaseType&>(obj), fieldName, src);
            });
    }
    return outcome;
}

} // mrdocs::detail::described_write

// It uses the declarations above
#include "buildPolymorphic.hpp"

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_ASSIGNFROMDOM_HPP
