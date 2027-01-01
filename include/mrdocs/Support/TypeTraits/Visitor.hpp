//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2023 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_SUPPORT_TYPETRAITS_VISITOR_HPP
#define MRDOCS_API_SUPPORT_TYPETRAITS_VISITOR_HPP

#include <mrdocs/Support/TypeTraits/TypeTraits.hpp>
#include <mrdocs/Support/Error/Assert.hpp>
#include <mrdocs/Support/Describe/Queries.hpp>
#include <mrdocs/Support/Describe/Concepts.hpp>
#include <type_traits>
#include <utility>

namespace mrdocs {

namespace detail {

/** Satisfied when `T` has the static constant `kind_id`, the tag of its objects.

    # Example
    @code{.cpp}
    struct Circle { static constexpr int kind_id = 0; };
    struct Square {};

    static_assert(has_kind_id<Circle>);
    static_assert(!has_kind_id<Square>);
    @endcode

    The error of `visit` then names the derived class that lacks the
    constant, such as `Square`.
*/
template<class T>
concept has_kind_id = requires { T::kind_id; };

/** Match a runtime kind against a list of derived types and dispatch.

    Walks the derived types `Head, Tail...`, comparing `info.Kind`
    against each type's `kind_id` constant. On the match, `info` is
    downcast to that derived type, keeping its cv and reference
    qualifiers, and `fn` is called with the downcast object followed by
    `args`. The list is exhaustive for a well-formed object, so a value
    matching none is unreachable.

    @param info The object with the `Kind` that selects the derived type.
    @param fn The function called with the downcast object and `args`.
    @param args Extra arguments forwarded to `fn`.
    @return The result of calling `fn`.
*/
template<class Head, class... Tail, class Info, class Fn, class... Args>
decltype(auto)
visitByKindId(Info& info, Fn&& fn, Args&&... args)
{
    static_assert(
        has_kind_id<Head>,
        "each class derived from a tagged base needs a static `kind_id`");
    if (info.Kind == Head::kind_id)
    {
        return std::forward<Fn>(fn)(
            static_cast<add_cvref_from_t<Info&, Head>>(info),
            std::forward<Args>(args)...);
    }
    if constexpr (sizeof...(Tail) > 0)
    {
        return visitByKindId<Tail...>(
            info, std::forward<Fn>(fn), std::forward<Args>(args)...);
    }
    else
    {
        MRDOCS_UNREACHABLE();
    }
}

} // namespace detail

/** Satisfied when `T` lists its derived classes and has the `Kind` that tells them apart.

    # Example
    @code{.cpp}
    enum class ShapeKind { Circle };
    struct Circle;
    struct Shape { ShapeKind Kind; };
    struct Circle : Shape
    {
        static constexpr ShapeKind kind_id = ShapeKind::Circle;
        int radius = 1;
    };
    MRDOCS_DESCRIBE_DERIVED(Shape, Circle)

    struct Disk;
    struct Figure {}; // no `Kind`
    struct Disk : Figure { int radius = 1; };
    MRDOCS_DESCRIBE_DERIVED(Figure, Disk)

    static_assert(tagged_base<Shape>);
    static_assert(!tagged_base<Figure>);
    static_assert(!tagged_base<Circle>); // no list
    @endcode

    A `Figure const&` can refer to a `Disk`, and nothing in the object
    says that it does. A comparison of two of them would miss a different
    `radius`, so @ref visit and the comparison operators of described
    types reject `Figure`.

    `describe::has_derived` holds for both, since
    `MRDOCS_DESCRIBE_DERIVED` reads no `Kind`. The `kind_id` of the
    derived classes is not part of this concept, because they can still be
    incomplete where it is checked. `visit` checks it.
*/
template<class T>
concept tagged_base =
    describe::has_derived<T> &&
    requires(T const& object) { object.Kind; };

/** Call a function with an object of a tagged class hierarchy, as its derived class.

    # Example
    @code{.cpp}
    enum class ShapeKind { Circle, Square };

    struct Shape
    {
        ShapeKind Kind; // the tag
    };

    struct Circle : Shape
    {
        static constexpr ShapeKind kind_id = ShapeKind::Circle;
        int radius = 1;
        Circle() : Shape{kind_id} {}
    };

    struct Square : Shape
    {
        static constexpr ShapeKind kind_id = ShapeKind::Square;
        int side = 2;
        Square() : Shape{kind_id} {}
    };

    MRDOCS_DESCRIBE_DERIVED(Shape, Circle, Square) // the list

    int
    width(Shape const& shape)
    {
        return visit(shape, []<class T>(T const& concrete) -> int {
            if constexpr (std::is_same_v<T, Circle>)
                return 2 * concrete.radius;
            else
                return concrete.side;
        });
    }

    Square const square;
    int const squareWidth = width(square);
    assert(squareWidth == 2);
    @endcode

    `Shape`, `Circle` and `Square` form a tagged class hierarchy, which
    @ref tagged_hierarchy explains. This function needs its list, its
    `Kind` and the `kind_id` of each derived class, all of them complete
    where it is called. Without the list or `Kind`, `Shape` is not a
    @ref tagged_base and no overload accepts it. Without the `kind_id`
    of `Square`, an assertion in the body fails and names `Square`.

    # Bases and derived classes
    Given a base, it calls `fn` with the object downcast to the class that
    has a `kind_id` equal to `info.Kind`, followed by `args`.

    Given a derived class, the type is already known, so there is nothing
    to select: `fn` is called with `info` directly.

    # Complexity
    Linear in the number of derived classes, plus the call of `fn`.

    @param info The object to visit. When it is a base, `info.Kind`
        selects the derived class.
    @param fn The function called with the concrete object and `args`.
    @param args Extra arguments forwarded to `fn`.
    @return The result of calling `fn` with the concrete object.
*/
template<
    class Info,
    class Fn,
    class... Args>
    requires (tagged_base<std::remove_cvref_t<Info>>
        || (!describe::has_derived<std::remove_cvref_t<Info>>
            && detail::has_kind_id<std::remove_cvref_t<Info>>))
decltype(auto)
visit(Info& info, Fn&& fn, Args&&... args)
{
    using Base = std::remove_cvref_t<Info>;
    if constexpr (tagged_base<Base>)
    {
        return [&]<class... Derived>(describe::list<Derived...>) -> decltype(auto)
        {
            return detail::visitByKindId<typename Derived::type...>(
                info, std::forward<Fn>(fn), std::forward<Args>(args)...);
        }(describe::describe_derived<Base>{});
    }
    else
    {
        return std::forward<Fn>(fn)(info, std::forward<Args>(args)...);
    }
}

} // mrdocs

#endif // MRDOCS_API_SUPPORT_TYPETRAITS_VISITOR_HPP
