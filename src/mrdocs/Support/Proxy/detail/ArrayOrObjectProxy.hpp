//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_PROXY_DETAIL_ARRAYOROBJECTPROXY_HPP
#define MRDOCS_LIB_SUPPORT_PROXY_DETAIL_ARRAYOROBJECTPROXY_HPP

#include "ProxyAdapter.hpp"
#include "ProxyFunction.hpp"
#include <mrdocs/Dom.hpp>
#include <string_view>
#include <type_traits>
#include <utility>

namespace mrdocs::detail {

/** The part that @ref ObjectProxy and @ref ArrayProxy have in common.

    It has the adapter, the state, the target and the functions of the proxy.
    The two derived classes add the reads and writes of an object or of an
    array.

    @tparam Adapter The class that reads the C++ object, such as
    `CounterProxyAdapter`.
    @tparam ArrayOrObjectImpl `dom::ObjectImpl` for an object, or
    `dom::ArrayImpl` for an array.
*/
template <proxy_adapter Adapter, class ArrayOrObjectImpl>
class ArrayOrObjectProxy
    : public ArrayOrObjectImpl
    , public Proxy
{
protected:
    /// The class that reads and writes the C++ object.
    Adapter adapter_;

public:
    /** Return the adapter.
    */
    Adapter const&
    adapter() const noexcept
    {
        return adapter_;
    }

    /// @copydoc Proxy::target
    ProxyTarget
    target() const final
    {
        return targetOfProxyAdapter(adapter_);
    }

    /// @copydoc Proxy::state
    ProxyState const&
    state() const noexcept final
    {
        return *adapter_.state();
    }

    /** Return `equals`, a function in the lists of the adapter, or an undefined value.

        The lists are `constMembers`, and `mutableMembers` when the adapter can
        change its C++ object.

        @param name The name of the function.
    */
    dom::Value
    function(std::string_view name) const final
    {
        static constexpr ProxyEquals equals;
        if (name == ProxyEquals::name)
        {
            return bind(equals);
        }
        if constexpr (requires { Adapter::constMembers; })
        {
            for (auto const& member : Adapter::constMembers)
            {
                if (name == member.name)
                {
                    return bind(member);
                }
            }
        }
        // The conditions are nested because naming the list also compiles it,
        // and an adapter that only reads can have a list that does not compile
        if constexpr (!std::is_const_v<adapted_t<Adapter>>)
        {
            if constexpr (requires { Adapter::mutableMembers; })
            {
                for (auto const& member : Adapter::mutableMembers)
                {
                    if (name == member.name)
                    {
                        return bind(member);
                    }
                }
            }
        }
        return {};
    }

protected:
    /** Construct a proxy.

        @param adapter The adapter of the C++ object.
    */
    explicit
    ArrayOrObjectProxy(Adapter adapter)
        : adapter_(std::move(adapter))
    {
    }

    /** Throw a `std::runtime_error` when the proxy is not valid.

        @param key The key the script used, or an empty string.
    */
    void
    requireValid(std::string_view const key = {}) const
    {
        state().requireValid(adapter_.name(), key);
    }

private:
    template <class Member>
    dom::Value
    bind(Member const& member) const
    {
        return dom::newFunction<ProxyFunction<Adapter, Member>>(
            adapter_, member);
    }
};

} // mrdocs::detail

#endif // MRDOCS_LIB_SUPPORT_PROXY_DETAIL_ARRAYOROBJECTPROXY_HPP
