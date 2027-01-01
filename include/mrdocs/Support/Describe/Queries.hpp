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

#ifndef MRDOCS_API_SUPPORT_DESCRIBE_QUERIES_HPP
#define MRDOCS_API_SUPPORT_DESCRIBE_QUERIES_HPP

/** Compile-time descriptions of structs, enums, and their bases.

    A small, self-contained description library inspired by
    Boost.Describe. Besides the MRDOCS_DESCRIBE_* macros, the public API
    includes a number of traits and queries we need for documenting types
    in Mr.Docs.
*/
namespace mrdocs::describe {

/** A compile-time list of descriptor types.

    It is what the queries of this file return, and what `for_each`
    takes. The descriptors in it are unspecified types with a few static
    members, which `for_each` gives access to.

    # Example
    @code{.cpp}
    struct Point { int x; int y; };
    MRDOCS_DESCRIBE_STRUCT(Point, (), (x, y))

    // list<descriptor of x, descriptor of y>
    using Members = describe::describe_members<Point>;
    @endcode
*/
template<class... T>
struct list {};

/** The described data members of `T`, as a `list` of member descriptors.

    Any type that is not described is an error, so test with
    @ref has_members first. The members of the bases of `T` are not in
    the list.
*/
template<class T>
using describe_members =
    decltype(mrdocs_member_descriptor_fn(static_cast<T**>(nullptr)));

/** The described direct bases of `T`, as a `list` of base descriptors.

    Any type that is not described is an error, so test with
    @ref has_bases first. The `type` of each descriptor is one base.
*/
template<class T>
using describe_bases =
    decltype(mrdocs_base_descriptor_fn(static_cast<T**>(nullptr)));

/** The described enumerators of `E`, as a `list` of enumerator descriptors.

    Any type that is not described with MRDOCS_DESCRIBE_ENUM is an
    error, so test with `has_describe_enumerators` first.
*/
template<class E>
using describe_enumerators =
    decltype(mrdocs_enum_descriptor_fn(static_cast<E**>(nullptr)));

/** The classes derived from `T`, as a `list` of descriptors.

    Any type without MRDOCS_DESCRIBE_DERIVED is an error, so test with
    @ref has_derived first. The `type` of a descriptor may be incomplete
    where the file includes only the header of the base.
*/
template<class T>
using describe_derived =
    decltype(mrdocs_derived_descriptor_fn(static_cast<T**>(nullptr)));

} // namespace mrdocs::describe

#endif // MRDOCS_API_SUPPORT_DESCRIBE_QUERIES_HPP
