//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_PROXY_DETAIL_PROXYFUNCTION_HPP
#define MRDOCS_LIB_SUPPORT_PROXY_DETAIL_PROXYFUNCTION_HPP

#include "ProxyAdapter.hpp"
#include <mrdocs/Dom.hpp>
#include <string_view>

namespace mrdocs::detail {

/** The function `equals`, which every object and array proxy has.

    @code{.js}
    symbol.equals(ctx.corpus.get(symbol.id));  // true
    @endcode

    It returns whether both proxies represent the same C++ object. Any other
    argument gives false.
*/
struct ProxyEquals
{
    /// The name of the function in a script.
    static constexpr std::string_view name = "equals";

    /** Compare the target of a proxy with the one of the first argument.

        @param adapter The adapter of the proxy.
        @param args The arguments of the script.
        @return Whether both represent the same C++ object.
    */
    template <proxy_adapter Adapter>
    dom::Expected<dom::Value>
    operator()(Adapter const& adapter, dom::Array const& args) const
    {
        ProxyTarget const target = targetOfProxyAdapter(adapter);
        return dom::Value(
            target.address && args.size() > 0 &&
            target == proxyTargetOf(args.get(0)));
    }
};

/** A function of a proxy, such as `ctx.corpus.lookup`.

    A script can keep the function and drop the proxy, so the function holds a
    copy of the adapter. The copy represents the same C++ object and shares the
    state.

    @tparam Adapter The adapter of the proxy.
    @tparam Member @ref ProxyMember or @ref ProxyEquals.
*/
template <proxy_adapter Adapter, class Member>
class ProxyFunction final
    : public dom::FunctionImpl
    , public Proxy
{
    Adapter adapter_;
    Member const* member_;

public:
    /** Construct a function of a proxy.

        @param adapter The adapter of the proxy, which the function copies.
        @param member The entry of the function, with static storage.
    */
    ProxyFunction(Adapter const& adapter, Member const& member)
        : adapter_(adapter)
        , member_(&member)
    {
    }

    /// Call the function, or throw when the proxy is not valid.
    dom::Expected<dom::Value>
    call(dom::Array const& args) const override
    {
        state().requireValid(adapter_.name(), member_->name);
        return (*member_)(adapter_, args);
    }

    /// Return the target of the proxy, with the entry of the function.
    ProxyTarget
    target() const override
    {
        ProxyTarget result = targetOfProxyAdapter(adapter_);
        result.member = member_;
        return result;
    }

    /// @copydoc Proxy::state
    ProxyState const&
    state() const noexcept override
    {
        return *adapter_.state();
    }

    /// Return an undefined value, since a function has no functions.
    dom::Value
    function(std::string_view) const override
    {
        return {};
    }
};

} // mrdocs::detail

#endif // MRDOCS_LIB_SUPPORT_PROXY_DETAIL_PROXYFUNCTION_HPP
