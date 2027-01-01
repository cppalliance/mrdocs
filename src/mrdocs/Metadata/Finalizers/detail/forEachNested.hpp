//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_FOREACHNESTED_HPP
#define MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_FOREACHNESTED_HPP

#include <mrdocs/Support/Describe/Concepts.hpp>
#include <mrdocs/Support/Describe/ForEach.hpp>
#include <concepts>
#include <ranges>
#include <type_traits>

namespace mrdocs::detail {

/*  Call a function with a member when it is a `Wanted`, or with each one inside it.

    A member can be a value of any type. A `bool` has nothing inside, so the
    call does nothing with it.
*/
template <class... Wanted, class Member, class F>
void
forEachNestedInMember(Member& member, F const& f);

/*  Call a function with each `Wanted` inside the members of an object.

    # Example
    @code{.cpp}
    template <class T> struct box {};
    using callback = box<int> (*)(char);
    @endcode

    With `Polymorphic<Type>` as `Wanted`, the pointer type of `callback` gives
    the function type `box<int>(char)`:

    @code{.cpp}
    Symbol const& callback = corpus.lookup("callback").value();
    PointerType const& pointer = callback.asTypedef().Type->asPointer();
    std::vector<std::string> names;
    forEachNested<Polymorphic<Type>>(
        pointer, [&](Polymorphic<Type> const& nested)
    {
        names.push_back(toString(*nested));
    });
    assert(names == std::vector<std::string>{"box<int>(char)"});
    @endcode

    The search stops at a `Wanted`, so it gives neither `box<int>` nor `char`.
    A second call, with the function type as the object, gives those two.

    @tparam Wanted The types to look for.
    @param object The object, such as a `FunctionSymbol`. When it is not
    const, `f` can change what it gets.
    @param f The function, which accepts a reference to each `Wanted`.
*/
template <class... Wanted, class Object, class F>
requires describe::has_members<std::remove_const_t<Object>>
void
forEachNested(Object& object, F const& f)
{
    describe::for_each_member<std::remove_const_t<Object>>(
        [&](auto const member)
    {
        forEachNestedInMember<Wanted...>(object.*member.pointer, f);
    });
}

template <class... Wanted, class Member, class F>
void
forEachNestedInMember(Member& member, F const& f)
{
    using Value = std::remove_const_t<Member>;
    if constexpr ((std::same_as<Value, Wanted> || ...))
    {
        f(member);
    }
    else if constexpr (std::ranges::range<Member>)
    {
        for (auto& element : member)
        {
            forEachNestedInMember<Wanted...>(element, f);
        }
    }
    else if constexpr (requires { member.valueless_after_move(); })
    {
        visit(*member, [&](auto& object)
        {
            forEachNestedInMember<Wanted...>(object, f);
        });
    }
    else if constexpr (requires { *member; member.has_value(); })
    {
        if (member.has_value())
        {
            forEachNestedInMember<Wanted...>(*member, f);
        }
    }
    else if constexpr (describe::has_members<Value>)
    {
        forEachNested<Wanted...>(member, f);
    }
}

} // mrdocs::detail

#endif // MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_FOREACHNESTED_HPP
