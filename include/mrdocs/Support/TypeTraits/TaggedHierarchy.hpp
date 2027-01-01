//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_SUPPORT_TYPETRAITS_TAGGEDHIERARCHY_HPP
#define MRDOCS_API_SUPPORT_TYPETRAITS_TAGGEDHIERARCHY_HPP

#include <mrdocs/Support/Describe/Compare.hpp>
#include <mrdocs/Support/Describe/Enum.hpp>
#include <mrdocs/Support/Describe/Queries.hpp>
#include <mrdocs/Support/TypeTraits/Visitor.hpp>
#include <array>
#include <compare>
#include <concepts>
#include <string_view>
#include <type_traits>
#include <utility>

namespace mrdocs {

namespace detail {

/** Satisfied when no code outside the hierarchy of `T` can copy or move a `T` alone. */
template<class T>
concept unsliceable =
    !requires(T const& other) { ::new T(other); } &&
    !requires(T& other) { ::new T(other); } &&
    !requires(T& other) { ::new T(std::move(other)); } &&
    !std::is_assignable_v<T&, T&> &&
    !std::is_copy_assignable_v<T> &&
    !std::is_move_assignable_v<T>;

/** Satisfied when two objects of `T` have `==` and a strong `<=>`. */
template<class T>
concept strongly_ordered_object = requires(T const& a, T const& b)
{
    { a == b } -> std::convertible_to<bool>;
    { a <=> b } -> std::convertible_to<std::strong_ordering>;
};

/** Satisfied when `T` is a complete class. */
template<class T>
concept complete_class = requires { sizeof(T); };

/** Satisfied when `T` is a class that ends the hierarchy of `Base`. */
template<class T, class Base>
concept final_class_of =
    complete_class<T> &&
    std::derived_from<T, Base> &&
    std::is_final_v<T>;

/** Satisfied when any code can copy, move and assign a `T`. */
template<class T>
concept copyable_and_movable =
    std::is_copy_constructible_v<T> &&
    std::is_move_constructible_v<T> &&
    std::is_copy_assignable_v<T> &&
    std::is_move_assignable_v<T>;

/** A type that exists only for a value known at compile time. */
template<auto V>
struct ConstantValue
{
};

/** Satisfied when the `kind_id` of `T` is a constant of the type of `Base::Kind`. */
template<class T, class Base>
concept kind_tagged_as = has_kind_id<T> && std::same_as<
    std::remove_cvref_t<decltype(T::kind_id)>,
    std::remove_cvref_t<decltype(Base::Kind)>> &&
    requires { typename ConstantValue<T::kind_id>; };

/** Return true when no two classes have the same `kind_id`. */
template<class... Derived>
consteval
bool
haveDistinctKinds()
{
    auto const classesOf = [](auto kind) {
        return (0 + ... + static_cast<int>(Derived::kind_id == kind));
    };
    return ((classesOf(Derived::kind_id) == 1) && ...);
}

/** Return true when each enumerator is the `kind_id` of one of the classes. */
template<class... Derived, class... Enumerators>
consteval
bool
haveEveryKind(describe::list<Enumerators...>)
{
    auto const hasClass = [](auto kind) {
        return ((Derived::kind_id == kind) || ...);
    };
    return (hasClass(Enumerators::value) && ...);
}

/** Satisfied when the described enum `Kind` and the classes match one to one. */
template<class Kind, class... Derived>
concept one_class_per_enumerator =
    describe::has_describe_enumerators<Kind>::value &&
    haveDistinctKinds<Derived...>() &&
    haveEveryKind<Derived...>(describe::describe_enumerators<Kind>{});

/** Satisfied when `toString` gives the text of a kind. */
template<class Kind>
concept printable_kind = requires(Kind kind)
{
    { toString(kind) } -> std::convertible_to<std::string_view>;
};

/** A function object that accepts the listed classes and no other type. */
template<class... Derived>
struct AcceptsOnly
{
    template<class T>
        requires (std::same_as<std::remove_const_t<T>, Derived> || ...)
    void
    operator()(T&) const
    {
    }
};

/** Satisfied when `visit` reaches each class through a reference to `Base`. */
template<class Base, class... Derived>
concept visitable_as = requires(Base& object, Base const& constObject)
{
    { mrdocs::visit(object, AcceptsOnly<Derived...>{}) } -> std::same_as<void>;
    { mrdocs::visit(constObject, AcceptsOnly<Derived...>{}) } -> std::same_as<void>;
};

template<class Base, class List>
inline constexpr bool allFinal = false;

template<class Base, class... Listed>
inline constexpr bool allFinal<Base, describe::list<Listed...>> =
    (final_class_of<typename Listed::type, Base> && ...);

/** Satisfied when each listed class is complete, derives from `Base` and is `final`. */
template<class Base>
concept has_final_classes =
    allFinal<Base, describe::describe_derived<Base>>;

template<class Base, class List>
inline constexpr bool allCopyable = false;

template<class Base, class... Listed>
inline constexpr bool allCopyable<Base, describe::list<Listed...>> =
    (copyable_and_movable<typename Listed::type> && ...);

/** Satisfied when each listed class can be copied, moved and assigned. */
template<class Base>
concept has_copyable_classes =
    allCopyable<Base, describe::describe_derived<Base>>;

template<class Base, class List>
inline constexpr bool allTagged = false;

template<class Base, class... Listed>
inline constexpr bool allTagged<Base, describe::list<Listed...>> =
    (kind_tagged_as<typename Listed::type, Base> && ...);

/** Satisfied when the `kind_id` of each listed class is a `Kind` of `Base`. */
template<class Base>
concept has_tagged_classes =
    allTagged<Base, describe::describe_derived<Base>>;

template<class Base, class List>
inline constexpr bool oneForEach = false;

template<class Base, class... Listed>
inline constexpr bool oneForEach<Base, describe::list<Listed...>> =
    one_class_per_enumerator<
        std::remove_cvref_t<decltype(Base::Kind)>,
        typename Listed::type...>;

/** Satisfied when the listed classes and the enumerators of `Kind` match. */
template<class Base>
concept has_one_class_per_kind =
    oneForEach<Base, describe::describe_derived<Base>>;

template<class Base, class List>
inline constexpr bool allOrdered = false;

template<class Base, class... Listed>
inline constexpr bool allOrdered<Base, describe::list<Listed...>> =
    (strongly_ordered_object<typename Listed::type> && ...);

/** Satisfied when each listed class has `==` and a strong `<=>`. */
template<class Base>
concept has_ordered_classes =
    allOrdered<Base, describe::describe_derived<Base>>;

template<class Base, class List>
inline constexpr bool allVisitable = false;

template<class Base, class... Listed>
inline constexpr bool allVisitable<Base, describe::list<Listed...>> =
    visitable_as<Base, typename Listed::type...>;

/** Satisfied when `visit` reaches each listed class through `Base`. */
template<class Base>
concept has_visitable_classes =
    allVisitable<Base, describe::describe_derived<Base>>;

} // namespace detail

/** Satisfied when `Base` and the classes in its list form a tagged class hierarchy.

    # Example
    @code{.cpp}
    enum class ShapeKind { Circle, Square };
    MRDOCS_DESCRIBE_ENUM(ShapeKind, Circle, Square)

    struct Shape
    {
        ShapeKind Kind; // the tag
        virtual ~Shape() = default;

    protected:
        explicit Shape(ShapeKind kind) : Kind(kind) {}
        Shape(Shape const&) = default;
        Shape(Shape&&) = default;
        Shape& operator=(Shape const&) = default;
        Shape& operator=(Shape&&) = default;
    };
    MRDOCS_DESCRIBE_STRUCT(Shape, (), (Kind))

    struct Circle final : Shape
    {
        static constexpr ShapeKind kind_id = ShapeKind::Circle;
        int radius = 1;
        Circle() : Shape(kind_id) {}
    };
    MRDOCS_DESCRIBE_STRUCT(Circle, (Shape), (radius))

    struct Square final : Shape
    {
        static constexpr ShapeKind kind_id = ShapeKind::Square;
        int side = 2;
        Square() : Shape(kind_id) {}
    };
    MRDOCS_DESCRIBE_STRUCT(Square, (Shape), (side))

    MRDOCS_DESCRIBE_DERIVED(Shape, Circle, Square) // the list

    static_assert(tagged_hierarchy<Shape>);
    @endcode

    This hierarchy is rejected: `Disk` is not `final`, `Ring` repeats its
    `kind_id`, and no class has `DotKind::Point`.
    @code{.cpp}
    enum class DotKind { Disk, Point };
    MRDOCS_DESCRIBE_ENUM(DotKind, Disk, Point)

    struct Dot { DotKind Kind; }; // any code can copy it alone
    struct Disk : Dot { static constexpr DotKind kind_id = DotKind::Disk; };
    struct Ring final : Dot { static constexpr DotKind kind_id = DotKind::Disk; };
    MRDOCS_DESCRIBE_DERIVED(Dot, Disk, Ring)

    static_assert(!tagged_hierarchy<Dot>);
    @endcode

    # Tagged class hierarchies
    Each family of polymorphic metadata, such as `Symbol`, `Type` or
    `doc::Block`, has this shape:

    @li The base has a member `Kind`, the tag, whose value says which
        class an object is. It satisfies @ref tagged_base and has a
        virtual destructor. Its copies and assignments are protected, to
        prevent object slicing: no other code can copy the base alone.
    @li `MRDOCS_DESCRIBE_DERIVED` lists the derived classes. Each one is
        `final`, can be copied, moved and assigned, and has a static
        constant `kind_id`, the value of `Kind` in its objects.
    @li `Kind` is a described enum with one class for each enumerator,
        and `toString` gives the text of each value.
    @li The base and each derived class have `==` and a strong `<=>`.
    @li @ref visit calls a function with the object as its derived class.

    The assertion goes after the list, such as in `Metadata/Type.hpp`,
    where every derived class is complete. The one of `Symbol` is in
    `Metadata.hpp`.
*/
template<class Base>
concept tagged_hierarchy =
    tagged_base<Base> &&
    std::has_virtual_destructor_v<Base> &&
    detail::unsliceable<Base> &&
    detail::strongly_ordered_object<Base> &&
    detail::printable_kind<std::remove_cvref_t<decltype(Base::Kind)>> &&
    detail::has_final_classes<Base> &&
    detail::has_copyable_classes<Base> &&
    detail::has_tagged_classes<Base> &&
    detail::has_one_class_per_kind<Base> &&
    detail::has_ordered_classes<Base> &&
    detail::has_visitable_classes<Base>;

} // namespace mrdocs

#endif // MRDOCS_API_SUPPORT_TYPETRAITS_TAGGEDHIERARCHY_HPP
