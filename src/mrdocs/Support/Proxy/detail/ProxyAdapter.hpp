//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_PROXY_DETAIL_PROXYADAPTER_HPP
#define MRDOCS_LIB_SUPPORT_PROXY_DETAIL_PROXYADAPTER_HPP

#include "../../Proxy.hpp"
#include "../ProxyMember.hpp"
#include <concepts>
#include <iterator>
#include <memory>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>

namespace mrdocs::detail {

/** The class of the C++ object of an adapter, `const` when it only reads it.

    It is what the pointer that `object()` returns points to.
*/
template <class Adapter>
using adapted_t = std::remove_pointer_t<
    decltype(std::declval<Adapter const&>().object())>;

/** Satisfied when the lists of functions of an adapter have the right type.

    Both lists are optional. An adapter that only reads its C++ object does not
    need the functions of `mutableMembers`, so they are not checked.
*/
template <class Adapter>
concept has_valid_members =
    (!requires { Adapter::constMembers; } ||
        requires
        {
            { *std::begin(Adapter::constMembers) } -> std::same_as<
                ProxyMember<Adapter, adapted_t<Adapter> const> const&>;
        }) &&
    (std::is_const_v<adapted_t<Adapter>> ||
        !requires { Adapter::mutableMembers; } ||
        requires
        {
            { *std::begin(Adapter::mutableMembers) } -> std::same_as<
                ProxyMember<Adapter, adapted_t<Adapter>> const&>;
        });

/** Satisfied when an adapter has no `target`, or one that a proxy can use.
*/
template <class Adapter>
concept has_valid_target =
    !requires { &Adapter::target; } ||
    requires(Adapter const& adapter)
    {
        { adapter.target() } -> std::same_as<ProxyTarget>;
    };

/** Satisfied when a class defines what the adapters of objects and arrays share.

    @li `name()` returns what the script calls the proxy, for the errors.
    @li `object()` returns a pointer to the C++ object, or `nullptr` when the
    object is gone.
    @li `state()` returns the state that the proxy shares. It is
    `ProxyState::alwaysValid()` when nobody invalidates the proxy.
    @li `constMembers` and `mutableMembers` are optional arrays of
    @ref ProxyMember, `static` and public.
    @li `target()` is optional. An adapter defines it when its proxy represents
    another object than the one `object()` returns.

    @tparam Adapter The class to check, such as `CounterProxyAdapter`.
*/
template <class Adapter>
concept proxy_adapter =
    std::copy_constructible<Adapter> &&
    requires(Adapter const& adapter)
    {
        { adapter.name() } -> std::convertible_to<std::string_view>;
        { adapter.object() } -> std::convertible_to<void const*>;
        { adapter.state() } ->
            std::same_as<std::shared_ptr<ProxyState const> const&>;
    } &&
    has_valid_members<Adapter> &&
    has_valid_target<Adapter>;

/** Return the target of the proxy of an adapter.

    The C++ object of a proxy that is not valid can be gone, so its target has
    no address.
*/
template <proxy_adapter Adapter>
ProxyTarget
targetOfProxyAdapter(Adapter const& adapter)
{
    if (!adapter.state()->valid())
    {
        return {};
    }
    if constexpr (requires { adapter.target(); })
    {
        return adapter.target();
    }
    else
    {
        return {adapter.object(), typeid(adapted_t<Adapter>)};
    }
}

} // mrdocs::detail

#endif // MRDOCS_LIB_SUPPORT_PROXY_DETAIL_PROXYADAPTER_HPP
