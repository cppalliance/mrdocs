//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_PROXY_PROXYMEMBER_HPP
#define MRDOCS_LIB_SUPPORT_PROXY_PROXYMEMBER_HPP

#include <mrdocs/Dom.hpp>
#include <string>
#include <string_view>

namespace mrdocs {

/** A function that a proxy gives to scripts.

    An adapter lists the functions that read its C++ object, and the ones
    that change it:

    @code{.cpp}
    static constexpr ProxyMember<CounterProxyAdapter, Counter const>
    constMembers[] = {{"isZero", &CounterProxyAdapter::isZero}};

    static constexpr ProxyMember<CounterProxyAdapter, Counter>
    mutableMembers[] = {{"add", &CounterProxyAdapter::add}};
    @endcode

    A script can then call `counter.isZero()` and `counter.add(3)`.

    @tparam Adapter The adapter that has the list. It satisfies
    @ref object_proxy_adapter or @ref array_proxy_adapter.
    @tparam CppObject The class of the C++ object that the proxy represents,
    such as `Counter`. It is `const` in the list of functions that only read
    the object.
*/
template <class Adapter, class CppObject>
struct ProxyMember
{
    /// The name of the function in a script.
    std::string_view name;

    /// The member function of the adapter.
    dom::Expected<dom::Value>
    (Adapter::*function)(CppObject&, dom::Array const&) const;

    /** Call the function on the C++ object of an adapter.

        @param adapter The adapter.
        @param args The arguments of the script.
        @return What the function returns, or an error when the C++ object is
        gone.
    */
    dom::Expected<dom::Value>
    operator()(Adapter const& adapter, dom::Array const& args) const
    {
        CppObject* const object = adapter.object();
        if (!object)
        {
            return dom::Unexpected(dom::Error(
                std::string(name) + ": the object is gone"));
        }
        return (adapter.*function)(*object, args);
    }
};

} // mrdocs

#endif // MRDOCS_LIB_SUPPORT_PROXY_PROXYMEMBER_HPP
