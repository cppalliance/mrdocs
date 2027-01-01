//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_CONTEXTPARTPROXYADAPTER_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_CONTEXTPARTPROXYADAPTER_HPP

#include "../Proxy.hpp"
#include "../Proxy/ObjectProxy.hpp"
#include <mrdocs/Dom.hpp>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace mrdocs {

// The adapter of an object of the configuration that a script reads from `ctx`,
// which is `ctx.config` or `ctx.params`. The errors call it by that name.
//
// Its `target`, the object that two proxies are compared by, is the one of the
// object in it. It never changes, since the configuration does not change.
class ContextPartProxyAdapter
{
    std::shared_ptr<ProxyState const> state_;
    std::string name_;
    dom::Object object_;

public:
    ContextPartProxyAdapter(
        std::shared_ptr<ProxyState const> state,
        std::string name,
        dom::Object partObject)
        : state_(std::move(state))
        , name_(std::move(name))
        , object_(std::move(partObject))
    {
    }

    // The part represents what the object in it represents. `ctx.config` is a
    // new part in each transform, and all of them represent one configuration
    ProxyTarget
    target() const
    {
        ProxyTarget const inner = proxyTargetOf(object_);
        return inner.address
            ? inner : ProxyTarget{object(), typeid(dom::ObjectImpl)};
    }

    std::string_view
    name() const
    {
        return name_;
    }

    dom::ObjectImpl*
    object() const
    {
        return object_.impl().get();
    }

    std::shared_ptr<ProxyState const> const&
    state() const
    {
        return state_;
    }

    dom::Value
    get(dom::ObjectImpl const& object, std::string_view const key) const
    {
        return object.get(key);
    }

    void
    set(dom::String key, dom::Value newValue)
    {
        object_.set(std::move(key), std::move(newValue));
    }

    bool
    exists(dom::ObjectImpl const& object, std::string_view const key) const
    {
        return object.exists(key);
    }

    std::size_t
    size(dom::ObjectImpl const& object) const
    {
        return object.size();
    }

    bool
    visit(
        dom::ObjectImpl const& object,
        std::function<bool(dom::String, dom::Value)> const& fn) const
    {
        return object.visit(fn);
    }
};

static_assert(object_proxy_adapter<ContextPartProxyAdapter>);

} // mrdocs

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_CONTEXTPARTPROXYADAPTER_HPP
