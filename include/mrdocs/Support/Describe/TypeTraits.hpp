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

#ifndef MRDOCS_API_SUPPORT_DESCRIBE_TYPETRAITS_HPP
#define MRDOCS_API_SUPPORT_DESCRIBE_TYPETRAITS_HPP

#include <mrdocs/Support/Describe/Queries.hpp>
#include <type_traits>

namespace mrdocs::describe {

namespace detail {

template<class, class = void>
struct has_describe_members_impl : std::false_type {};

template<class T>
struct has_describe_members_impl<T,
    std::void_t<describe_members<T>>> : std::true_type {};

template<class, class = void>
struct has_describe_bases_impl : std::false_type {};

template<class T>
struct has_describe_bases_impl<T,
    std::void_t<describe_bases<T>>> : std::true_type {};

template<class, class = void>
struct has_describe_enumerators_impl : std::false_type {};

template<class E>
struct has_describe_enumerators_impl<E,
    std::void_t<describe_enumerators<E>>> : std::true_type {};

template<class, class = void>
struct has_describe_derived_impl : std::false_type {};

template<class T>
struct has_describe_derived_impl<T,
    std::void_t<describe_derived<T>>> : std::true_type {};

} // namespace detail

/** A trait that is true when `T` has described members. */
template<class T>
using has_describe_members = detail::has_describe_members_impl<T>;

/** A trait that is true when `T` has described base classes. */
template<class T>
using has_describe_bases = detail::has_describe_bases_impl<T>;

/** A trait that is true when `E` has described enumerators. */
template<class E>
using has_describe_enumerators = detail::has_describe_enumerators_impl<E>;

/** A trait that is true when the classes derived from `T` are described.
*/
template<class T>
using has_describe_derived = detail::has_describe_derived_impl<T>;

} // namespace mrdocs::describe

#endif // MRDOCS_API_SUPPORT_DESCRIBE_TYPETRAITS_HPP
