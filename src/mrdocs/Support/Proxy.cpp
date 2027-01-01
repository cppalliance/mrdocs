//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "Proxy.hpp"
#include <functional>
#include <stdexcept>
#include <string>
#include <typeinfo>
#include <utility>

namespace mrdocs {

ProxyState::
ProxyState(std::string error)
    : error_(std::move(error))
{
}

std::shared_ptr<ProxyState const> const&
ProxyState::
alwaysValid()
{
    // The threads of a generator copy this pointer for each object they read.
    // It owns nothing, so a copy has no reference count to change, which all
    // the threads would do at the same address
    static ProxyState const state("this object is not valid");
    static std::shared_ptr<ProxyState const> const pointer(
        std::shared_ptr<void>(), &state);
    return pointer;
}

void
ProxyState::
throwInvalid(std::string_view const name, std::string_view const key) const
{
    std::string text(name);
    if (!key.empty())
    {
        text += '.';
        text += key;
    }
    text += ": ";
    text += error_;
    throw std::runtime_error(text);
}

namespace {

// `Impl` is `ObjectImpl`, `ArrayImpl` or `FunctionImpl`. A proxy whose C++
// object is gone has the identity of its implementation, like a value that is
// no proxy
template <class Impl>
ValueIdentity
identityOfImpl(Impl const* impl)
{
    if (auto const* const proxy = dynamic_cast<Proxy const*>(impl))
    {
        ProxyTarget const target = proxy->target();
        if (target.address)
        {
            return {target, typeid(*impl), &proxy->state()};
        }
    }
    return {{impl, typeid(Impl)}, typeid(Impl), nullptr};
}

} // (anon)

ValueIdentity
valueIdentityOf(dom::Object const& object)
{
    return identityOfImpl(object.impl().get());
}

ValueIdentity
valueIdentityOf(dom::Array const& array)
{
    return identityOfImpl(array.impl().get());
}

ValueIdentity
valueIdentityOf(dom::Function const& function)
{
    return identityOfImpl(function.impl().get());
}

ProxyTarget
proxyTargetOf(dom::Value const& value)
{
    Proxy const* proxy = nullptr;
    if (value.isObject())
    {
        proxy = dynamic_cast<Proxy const*>(value.getObject().impl().get());
    }
    else if (value.isArray())
    {
        proxy = dynamic_cast<Proxy const*>(value.getArray().impl().get());
    }
    else if (value.isFunction())
    {
        proxy = dynamic_cast<Proxy const*>(value.getFunction().impl().get());
    }
    return proxy ? proxy->target() : ProxyTarget();
}

} // mrdocs

std::size_t
std::hash<mrdocs::ValueIdentity>::
operator()(mrdocs::ValueIdentity const& identity) const noexcept
{
    std::size_t result = 0;
    for (std::size_t const part : {
             std::hash<void const*>()(identity.target.address),
             identity.target.type.hash_code(),
             std::hash<void const*>()(identity.target.member),
             identity.implementation.hash_code(),
             std::hash<void const*>()(identity.state)})
    {
        result ^= part + 0x9e3779b9 + (result << 6) + (result >> 2);
    }
    return result;
}
