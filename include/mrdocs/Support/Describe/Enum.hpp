//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_SUPPORT_DESCRIBE_ENUM_HPP
#define MRDOCS_API_SUPPORT_DESCRIBE_ENUM_HPP

#include <mrdocs/Support/Describe/Queries.hpp>
#include <mrdocs/Support/Describe/TypeTraits.hpp>
#include <mrdocs/Support/Describe/Concepts.hpp>
#include <mrdocs/Support/Describe/ForEach.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <type_traits>

namespace mrdocs::describe {

/** The enumerator of `E` that stands for the undefined (empty) state.

    Valid only when `has_undefined_enumerator<E>`. `toString` renders this value
    as the empty string, and generators treat a field holding it as absent (an
    empty optional). Declared with MRDOCS_DESCRIBE_ENUM_UNDEFINED.
*/
template<class E>
requires has_undefined_enumerator<E>
inline constexpr E undefined_enumerator =
    mrdocs_undefined_descriptor_fn(static_cast<E**>(nullptr));

namespace detail {

// The kebab-cased name of a single enumerator value V, materialized into
// static storage so a string_view over it stays valid at run time.

template <auto V>
consteval std::size_t
enumeratorKebabSize()
{
    std::string_view name;
    for_each(describe_enumerators<decltype(V)>{},
        [&](auto const& D) { if constexpr (std::remove_cvref_t<decltype(D)>::value == V) { name = D.name; } });
    return toKebabCase(name).size();
}

template <auto V>
consteval auto
enumeratorKebabArray()
{
    std::array<char, enumeratorKebabSize<V>()> arr{};
    std::string_view name;
    for_each(describe_enumerators<decltype(V)>{},
        [&](auto const& D) { if constexpr (std::remove_cvref_t<decltype(D)>::value == V) { name = D.name; } });
    std::string const kebab = toKebabCase(name);
    for (std::size_t i = 0; i < arr.size(); ++i) { arr[i] = kebab[i]; }
    return arr;
}

template <auto V>
inline constexpr auto enumeratorKebabStorage = enumeratorKebabArray<V>();

template <auto V>
inline constexpr std::string_view enumeratorKebab{
    enumeratorKebabStorage<V>.data(), enumeratorKebabStorage<V>.size()};

// Find the descriptor for enumerator `e` and return its name, recursing over
// the descriptor list. Every branch returns either a view over static storage
// (a string literal for the raw name, a static array for the kebab name) or an
// empty view, never a local or a parameter, so escape analysis has nothing to
// flag -- returning the match directly, rather than assigning a local inside a
// lambda, is what keeps it that way.

template <class E>
constexpr std::string_view
enumRawName(E, list<>) noexcept
{
    return {};
}

template <class E, class D0, class... Ds>
constexpr std::string_view
enumRawName(E e, list<D0, Ds...>) noexcept
{
    if (D0::value == e)
    {
        return D0::name;
    }
    return enumRawName(e, list<Ds...>{});
}

template <class E>
constexpr std::string_view
enumKebabName(E, list<>) noexcept
{
    return {};
}

template <class E, class D0, class... Ds>
constexpr std::string_view
enumKebabName(E e, list<D0, Ds...>) noexcept
{
    if (D0::value == e)
    {
        return enumeratorKebab<D0::value>;
    }
    return enumKebabName(e, list<Ds...>{});
}

} // namespace detail

/** Return the name of enumerator `e` exactly as it was declared.

    No case transformation is applied; the kebab-case form is produced by
    @ref mrdocs::toString instead.

    @param e The enumerator to convert.
    @return The enumerator's declared name; the empty string for the undefined
        state (see MRDOCS_DESCRIBE_ENUM_UNDEFINED) or an unrecognized value.
*/
template <described E>
requires std::is_enum_v<E>
constexpr std::string_view
enum_to_string(E e) noexcept
{
    if constexpr (has_undefined_enumerator<E>)
    {
        if (e == undefined_enumerator<E>)
        {
            return {};
        }
    }
    return detail::enumRawName(e, describe_enumerators<E>{});
}

/** Parse a declared enumerator name into an enumerator.

    Inverse of @ref enum_to_string: `name` is matched against the enumerator
    names exactly as declared.

    @param name The declared name; an empty name selects the undefined state
        when the enum has one (see MRDOCS_DESCRIBE_ENUM_UNDEFINED).
    @param e Set to the matching enumerator on success.
    @return `true` if `name` matched an enumerator, `false` otherwise.
*/
template <described E>
requires std::is_enum_v<E>
constexpr bool
enum_from_string(std::string_view name, E& e) noexcept
{
    if constexpr (has_undefined_enumerator<E>)
    {
        if (name.empty())
        {
            e = undefined_enumerator<E>;
            return true;
        }
    }
    bool found = false;
    for_each(describe_enumerators<E>{}, [&](auto const& D) {
        if (!found && std::string_view(D.name) == name)
        {
            e = D.value;
            found = true;
        }
    });
    return found;
}

} // namespace mrdocs::describe

namespace mrdocs {

/** Convert a described enumerator to its kebab-case string form.

    The kebab-case name of `e`, or the empty string for the enum's undefined
    state (see MRDOCS_DESCRIBE_ENUM_UNDEFINED). The raw declared name is
    available from @ref describe::enum_to_string.

    @param e The enumerator to convert.
    @return A view over static storage holding the enumerator's kebab-case name.
*/
template <class E>
    requires describe::has_describe_enumerators<E>::value
constexpr std::string_view
toString(E e) noexcept
{
    if constexpr (describe::has_undefined_enumerator<E>)
    {
        if (e == describe::undefined_enumerator<E>)
        {
            return {};
        }
    }
    return describe::detail::enumKebabName(
        e, describe::describe_enumerators<E>{});
}

} // namespace mrdocs

#endif // MRDOCS_API_SUPPORT_DESCRIBE_ENUM_HPP
