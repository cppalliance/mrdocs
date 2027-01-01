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

#ifndef MRDOCS_API_SUPPORT_DESCRIBE_FOREACH_HPP
#define MRDOCS_API_SUPPORT_DESCRIBE_FOREACH_HPP

#include <mrdocs/Support/Describe/Queries.hpp>
#include <mrdocs/Support/Describe/TypeTraits.hpp>
#include <mrdocs/Support/Describe/Concepts.hpp>
#include <array>
#include <concepts>
#include <cstddef>
#include <string_view>
#include <type_traits>
#include <utility>

namespace mrdocs::describe {

/** Invoke `f` with each descriptor in a descriptor list.

    @param f A callable invoked once per element, as `f(D{})`, where `D` is the
        descriptor type. Member descriptors expose `pointer` and `name`,
        enumerator descriptors expose `value` and `name`, and base descriptors
        expose a `type` alias.
*/
template<class... T, class F>
constexpr void
for_each(list<T...>, F&& f)
{
    (static_cast<void>(f(T{})), ...);
}

/** Invoke `f` with each member descriptor of `T`, inherited ones included.

    The members of the bases go first (recursively), then the members of
    `T` itself.

    Each descriptor exposes `pointer` and `name`. A descriptor for a member
    inherited from base `B` carries a `B::*` pointer, which still applies to a
    `T` object directly (`obj.*d.pointer`), so callers need not walk the base
    hierarchy themselves.

    @param f A callable invoked once per member descriptor, as `f(d)`.
*/
template<described T, class F>
constexpr void
for_each_member(F&& f)
{
    if constexpr (has_describe_bases<T>::value)
    {
        for_each(describe_bases<T>{}, [&](auto d) {
            for_each_member<typename std::decay_t<decltype(d)>::type>(f);
        });
    }
    if constexpr (has_describe_members<T>::value)
    {
        for_each(describe_members<T>{}, [&](auto d) { f(d); });
    }
}

namespace detail {
// Invoke `f(args...)`; when it returns void the call is treated as
// "keep going" (true), otherwise its result is contextually converted
// to bool. This lets a callback opt into early-exit just by returning a
// bool instead of void.
template<class F, class... Args>
constexpr bool
invokeContinue(F&& f, Args&&... args)
{
    if constexpr (std::is_void_v<std::invoke_result_t<F, Args...>>)
    {
        std::forward<F>(f)(std::forward<Args>(args)...);
        return true;
    }
    else
    {
        return static_cast<bool>(
            std::forward<F>(f)(std::forward<Args>(args)...));
    }
}
} // namespace detail

/** Invoke `f` with the name and value of each described member of `obj`.

    A value-yielding companion to `for_each_member<T>(f)`: instead of
    descriptors it hands the callback each member's source name (a
    `std::string_view`) and a reference to that member taken from `obj`.
    The reference keeps `obj`'s cv-qualification, so a `const` object
    yields `const` members. Inherited members are included; each
    descriptor's pointer applies to `obj` directly, so bases need no
    separate handling by the caller.

    `f` may be invoked as `f(name, value)` or as `f(value)`. If `f`
    returns `void` the walk always continues; if it returns something
    convertible to `bool`, a `false` result stops the walk early.

    @param obj The (possibly `const`) described object to walk.
    @param f   The callback; see above for the accepted forms.
    @return `true` if every member was visited, `false` if `f` stopped
            the walk early.
*/
template<class U, class F>
    requires described<std::remove_cvref_t<U>>
constexpr bool
for_each_member(U&& obj, F&& f)
{
    using T = std::remove_cvref_t<U>;
    bool keepGoing = true;
    for_each_member<T>(
        [&](auto d)
        {
            if (!keepGoing)
            {
                return;
            }
            auto& value = obj.*d.pointer;
            if constexpr (std::is_invocable_v<
                    F&, std::string_view, decltype(value)>)
            {
                keepGoing = detail::invokeContinue(
                    f, std::string_view(d.name), value);
            }
            else
            {
                keepGoing = detail::invokeContinue(f, value);
            }
        });
    return keepGoing;
}

/** Return the number of described members of `T`, counting inherited ones.

    @return The member count across `T` and its described base classes.
*/
template<class T>
consteval std::size_t
describedMemberCount()
{
    std::size_t n = 0;
    if constexpr (described<T>)
    {
        for_each_member<T>([&](auto) { ++n; });
    }
    return n;
}

namespace detail {
template<class L> struct describe_front;
template<class D0, class... Ds>
struct describe_front<list<D0, Ds...>> { using type = D0; };
} // namespace detail

/** The member-pointer type shared by the described members of `T`.

    Well-formed only when `T` has at least one own described member
    and all its members share a single type. That homogeneity is
    what lets the members be addressed by a runtime index (see
    @ref memberPointers).
*/
template<class T>
using member_pointer_t = std::remove_cvref_t<
    decltype(detail::describe_front<describe_members<T>>::type::pointer)>;

/** Return pointers to the described members of `T`, in the order described.

    Complements @ref describedMemberCount by giving O(1) access to
    the i-th described member: `t.*memberPointers<T>()[i]`. Requires
    the members to be homogeneous (a single type), so a plain array
    indexable at runtime can hold them. Use it to iterate a struct's
    members generically instead of hand-writing a per-member switch.

    @return An array with one pointer per described member of `T`.
*/
template<class T>
consteval std::array<member_pointer_t<T>, describedMemberCount<T>()>
memberPointers()
{
    std::array<member_pointer_t<T>, describedMemberCount<T>()> ptrs{};
    std::size_t i = 0;
    for_each_member<T>([&](auto d) { ptrs[i++] = d.pointer; });
    return ptrs;
}

/** Return `true` when every described member of `T` is a plain string.

    Inherited members count too. A plain string is a value of a type that
    is not described and converts to `std::string_view`.

    @return `true` when every described member is such a string, including
        vacuously when `T` has no members.
*/
template<class T>
consteval bool
describedMembersAllText()
{
    bool allText = true;
    if constexpr (described<T>)
    {
        for_each_member<T>([&](auto d) {
            using M = std::remove_cvref_t<decltype(std::declval<T const&>().*d.pointer)>;
            allText = allText && !described<M> &&
                      std::convertible_to<M, std::string_view>;
        });
    }
    return allText;
}

/** Whether a described type collapses to a single string.

    `true` when `T` is a described struct whose only described member
    (inherited ones included) is a plain string. Such a type is
    represented as that one string rather than as a nested object, both
    in the XML output and in the DOM. This is the single
    source of truth for that rule, shared by the XML writer and the
    `describedToDom` proxy.

    Examples:
    @li `ExprInfo` (its only member is the written expression) ->
        `true`; shown as the written string.
    @li `SourceInfo`, `FunctionSymbol` (many members) -> `false`.
    @li a described struct with one non-string member -> `false`.
*/
template<class T>
concept isSingleStringObject =
    has_describe_members<T>::value &&
    describedMemberCount<T>() == 1 &&
    describedMembersAllText<T>();

} // namespace mrdocs::describe

#endif // MRDOCS_API_SUPPORT_DESCRIBE_FOREACH_HPP
