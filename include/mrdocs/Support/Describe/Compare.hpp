//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_SUPPORT_DESCRIBE_COMPARE_HPP
#define MRDOCS_API_SUPPORT_DESCRIBE_COMPARE_HPP

#include <mrdocs/Support/Describe/Queries.hpp>
#include <mrdocs/Support/Describe/Concepts.hpp>
#include <mrdocs/Support/Describe/ForEach.hpp>
#include <mrdocs/Support/TypeTraits/Visitor.hpp>
#include <compare>
#include <type_traits>

namespace mrdocs {

/** Compare the described members of two objects, those of the bases first.

    It compares the members described on the bases of `T`, recursively and
    in the order of the description, then the members described on `T`.
    The first difference decides. A member that is an enum is compared by
    its underlying value, and any other with its `<=>`. The `<=>` of `T`
    and of its bases is never called.

    # Example
    @code{.cpp}
    RecordSymbol widget(widgetId);
    widget.Name = "widget";
    RecordSymbol sealed = widget;
    sealed.IsFinal = true;

    std::strong_ordering const asSymbols =
        compareMembers<Symbol>(sealed, widget);
    assert(asSymbols == 0); // the members of Symbol are equal
    std::strong_ordering const asRecords =
        compareMembers<RecordSymbol>(sealed, widget);
    assert(asRecords > 0); // IsFinal is a member of RecordSymbol
    @endcode

    The `<=>` of a base such as `Symbol` compares whole objects through
    their kind, so a derived `<=>` compares the inherited part with this
    function, which does not recurse into itself.

    A member with no `<=>` is a compile error in the body, which names the
    type of that member, where a constraint would only say that `T` does
    not meet it.

    # Complexity
    Linear in the size of the two objects.

    @tparam T The type that describes the members to compare.
    @param a The first object.
    @param b The second object.
    @return The order of the first members that differ, or `equal`.
*/
template <describe::has_members T>
std::strong_ordering
compareMembers(T const& a, T const& b)
{
    std::strong_ordering r = std::strong_ordering::equal;
    if constexpr (describe::has_bases<T>)
    {
        describe::for_each(
            describe::describe_bases<T>{},
            [&](auto D) {
                if (std::is_eq(r))
                {
                    using Base = typename decltype(D)::type;
                    r = compareMembers<Base>(a, b);
                }
            });
    }
    describe::for_each(
        describe::describe_members<T>{},
        [&](auto D) {
            if (std::is_eq(r))
            {
                using M = std::remove_cvref_t<
                    decltype(a.*D.pointer)>;
                if constexpr (std::is_enum_v<M>)
                {
                    using U = std::underlying_type_t<M>;
                    r = static_cast<U>(a.*D.pointer) <=>
                        static_cast<U>(b.*D.pointer);
                }
                else
                {
                    r = a.*D.pointer <=> b.*D.pointer;
                }
            }
        });
    return r;
}

/** Return `true` when every described member of two objects is equal.

    It reads the members @ref compareMembers reads and compares each
    with `==`, so it can stop earlier than `<=>`: two `Params` of
    different sizes differ without reading a parameter. A member with no
    `==` is a compile error in the body.

    @param a The first object.
    @param b The second object.
*/
template <describe::has_members T>
bool
equalMembers(T const& a, T const& b)
{
    bool same = true;
    if constexpr (describe::has_bases<T>)
    {
        describe::for_each(
            describe::describe_bases<T>{},
            [&](auto D) {
                using Base = typename decltype(D)::type;
                same = same && equalMembers<Base>(a, b);
            });
    }
    describe::for_each(
        describe::describe_members<T>{},
        [&](auto D) {
            same = same && a.*D.pointer == b.*D.pointer;
        });
    return same;
}

/** Satisfied when the described members of `T` are enough to compare it.

    # Example
    @code{.cpp}
    enum class ShapeKind { Circle };
    struct Circle;
    struct Shape { ShapeKind Kind = ShapeKind::Circle; };
    struct Circle : Shape
    {
        static constexpr ShapeKind kind_id = ShapeKind::Circle;
        int radius = 1;
    };
    struct Figure { ShapeKind Kind = ShapeKind::Circle; }; // no list
    MRDOCS_DESCRIBE_STRUCT(Shape, (), (Kind))
    MRDOCS_DESCRIBE_STRUCT(Circle, (Shape), (radius))
    MRDOCS_DESCRIBE_STRUCT(Figure, (), (Kind))
    MRDOCS_DESCRIBE_DERIVED(Shape, Circle)

    static_assert(comparable_by_description<Shape>);  // tagged, listed
    static_assert(comparable_by_description<Circle>); // has `kind_id`
    static_assert(!comparable_by_description<Figure>);
    @endcode

    A described type is accepted when it is a @ref tagged_base, or when it
    lists no derived classes and either has no member `Kind` or has a
    `kind_id`. A type with a `Kind`, no `kind_id` and no list is the base of a
    hierarchy whose list is not in sight, so its members alone would call
    two objects of different classes equal.

    The `<=>` and the `==` of described types accept these types.
*/
template <class T>
concept comparable_by_description =
    describe::has_members<T> &&
    (tagged_base<T> ||
     (!describe::has_derived<T> &&
      (!requires(T const& object) { object.Kind; } ||
       requires { T::kind_id; })));

/** Order two objects of a described type by all their described members.

    For the base of a tagged class hierarchy, such as `Symbol`, `Kind` is
    compared first and then the `<=>` of the derived class decides. Any
    other type compares the members of its bases and then its own. So
    `a <=> b` on two `Symbol const&` that refer to records differs when
    only `IsFinal` differs.
*/
template <comparable_by_description T>
std::strong_ordering
operator<=>(T const& a, T const& b)
{
    if constexpr (describe::has_derived<T>)
    {
        if (a.Kind != b.Kind)
        {
            return a.Kind <=> b.Kind;
        }
        return visit(a, [&]<class Derived>(Derived const& concrete)
            -> std::strong_ordering
        {
            return concrete <=> static_cast<Derived const&>(b);
        });
    }
    else
    {
        return compareMembers<T>(a, b);
    }
}

/** Return `true` when two objects of a described type have equal members.

    It has the two cases of the `operator<=>` above. It is written out
    because C++ derives no `==` from a `<=>` that is not defaulted.
*/
template <comparable_by_description T>
bool
operator==(T const& a, T const& b)
{
    if constexpr (describe::has_derived<T>)
    {
        return a.Kind == b.Kind &&
            visit(a, [&]<class Derived>(Derived const& concrete) -> bool
            {
                return concrete == static_cast<Derived const&>(b);
            });
    }
    else
    {
        return equalMembers<T>(a, b);
    }
}

} // namespace mrdocs

#endif // MRDOCS_API_SUPPORT_DESCRIBE_COMPARE_HPP
