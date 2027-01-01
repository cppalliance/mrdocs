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

#ifndef MRDOCS_API_SUPPORT_DESCRIBE_DETAIL_DESCRIPTORS_HPP
#define MRDOCS_API_SUPPORT_DESCRIBE_DETAIL_DESCRIPTORS_HPP

#include <mrdocs/Support/Describe/Queries.hpp>
#include <type_traits>

namespace mrdocs::describe::detail {

// The MRDOCS_DESCRIBE_* macros make the members, bases, enumerators and
// derived classes of a type discoverable by injecting an ADL function
// (mrdocs_member_descriptor_fn(T**), mrdocs_base_descriptor_fn(T**), etc)
// whose return type is the descriptor list. The *_fn_impl helpers below only
// build those list<...> return types.
//
// ADL is used, rather than specializing a trait in this detail namespace,
// because the descriptor has to be found from T alone, and a function in T's
// own namespace works for both ways of describing a type: a namespace-scope
// MRDOCS_DESCRIBE_STRUCT written after the type, and an in-class hidden friend
// from MRDOCS_DESCRIBE_CLASS (the only way to describe a class template in
// place). A trait specialization would instead have to be declared from a
// namespace enclosing this one, which a described type in a sibling namespace
// (e.g. mrdocs::doc) cannot do.
//
// The trade-off is that the injected functions live in the described type's
// own namespace, not here in detail, so a project documenting its own API must
// exclude them by name (the `**mrdocs_*_descriptor_fn` rule in docs/mrdocs.yml);
// a detail-namespace rule cannot reach them.

template<class... T>
list<T...> member_descriptor_fn_impl(int, T...);

template<class C, class B>
struct base_descriptor
{
    static_assert(std::is_base_of_v<B, C>,
        "A type listed as a base is not one");
    using type = B;
};

template<class C, class... Bs>
struct bases_descriptor_impl;

template<class C, class... Bs>
struct bases_descriptor_impl<C, list<Bs...>>
{
    using type = list<base_descriptor<C, Bs>...>;
};

template<class... T>
list<T...> enum_descriptor_fn_impl(int, T...);

template<auto P, auto N>
struct member_descriptor
{
    static constexpr auto pointer = P;
    static constexpr auto name    = N();
};

template<auto V, auto N>
struct enum_descriptor
{
    static constexpr auto value = V;
    static constexpr auto name  = N();
};

/** One class derived from a base, as an element of the list of that base.

    `type` may be incomplete, so forward declarations are enough to
    describe a base. It is a wrapper because `for_each` passes an object
    of each element, which an incomplete class cannot be.
*/
template<class C, class D>
struct derived_descriptor
{
    using type = D;
};

template<class... T>
list<T...> derived_descriptor_fn_impl(int, T...);

} // namespace mrdocs::describe::detail

#endif // MRDOCS_API_SUPPORT_DESCRIBE_DETAIL_DESCRIPTORS_HPP
