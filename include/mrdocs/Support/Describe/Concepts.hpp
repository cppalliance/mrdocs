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

#ifndef MRDOCS_API_SUPPORT_DESCRIBE_CONCEPTS_HPP
#define MRDOCS_API_SUPPORT_DESCRIBE_CONCEPTS_HPP

#include <mrdocs/Support/Describe/Queries.hpp>
#include <mrdocs/Support/Describe/TypeTraits.hpp>

namespace mrdocs::describe {

/** Satisfied when `T` is a described class or a described enum.

    # Example
    @code{.cpp}
    struct Point { int x; };
    MRDOCS_DESCRIBE_STRUCT(Point, (), (x))
    enum class Fill { Solid };
    MRDOCS_DESCRIBE_ENUM(Fill, Solid)
    struct Plain {};

    static_assert(describe::described<Point>);
    static_assert(describe::described<Fill>);
    static_assert(!describe::described<Plain>);
    @endcode
*/
template<class T>
concept described = has_describe_members<T>::value || has_describe_enumerators<T>::value;

/** Satisfied when `T` describes its members.

    `MRDOCS_DESCRIBE_STRUCT` and `MRDOCS_DESCRIBE_CLASS` describe the
    members of a class, and an empty list counts.

    # Example
    @code{.cpp}
    struct Point { int x; int y; };
    MRDOCS_DESCRIBE_STRUCT(Point, (), (x, y))
    struct Tag {};
    MRDOCS_DESCRIBE_STRUCT(Tag, (), ())
    enum class Fill { Solid };
    MRDOCS_DESCRIBE_ENUM(Fill, Solid)
    struct Plain {};

    static_assert(describe::has_members<Point>);
    static_assert(describe::has_members<Tag>); // the list is empty
    static_assert(!describe::has_members<Fill>); // it has enumerators
    static_assert(!describe::has_members<Plain>);
    @endcode

    It gives the same answer as `has_describe_members<T>::value`, but the
    requires-expression makes MSVC treat it as a wholly distinct atomic
    constraint. This avoids an MSVC bug where a constrained
    `operator<=>` in namespace `mrdocs` breaks the evaluation of the
    constraint of the unrelated `merge` template.
*/
template<class T>
concept has_members = requires {
    typename describe_members<T>;
};

/** Satisfied when `T` describes its bases.

    `MRDOCS_DESCRIBE_STRUCT` and `MRDOCS_DESCRIBE_CLASS` describe the
    bases of a type along with its members, and an empty list counts.

    # Example
    @code{.cpp}
    struct Shape { int area; };
    MRDOCS_DESCRIBE_STRUCT(Shape, (), (area))
    struct Circle : Shape { int radius; };
    MRDOCS_DESCRIBE_STRUCT(Circle, (Shape), (radius))
    struct Plain {};

    static_assert(describe::has_bases<Circle>);
    static_assert(describe::has_bases<Shape>); // the list is empty
    static_assert(!describe::has_bases<Plain>);
    @endcode
*/
template<class T>
concept has_bases = has_describe_bases<T>::value;

/** Satisfied when `T` lists the classes derived from it.

    `MRDOCS_DESCRIBE_DERIVED` gives a base that list, and an empty list
    counts.

    # Example
    @code{.cpp}
    struct Shape {};
    struct Circle : Shape {};
    struct Square : Shape {};
    MRDOCS_DESCRIBE_DERIVED(Shape, Circle, Square)

    static_assert(describe::has_derived<Shape>);
    static_assert(!describe::has_derived<Circle>);
    @endcode
*/
template<class T>
concept has_derived = has_describe_derived<T>::value;

/** Satisfied when `E` marks one enumerator as its undefined (empty) state. */
template<class E>
concept has_undefined_enumerator =
requires { mrdocs_undefined_descriptor_fn(static_cast<E**>(nullptr)); };

} // namespace mrdocs::describe

#endif // MRDOCS_API_SUPPORT_DESCRIBE_CONCEPTS_HPP
