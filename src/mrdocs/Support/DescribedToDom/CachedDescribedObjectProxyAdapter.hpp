//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_CACHEDDESCRIBEDOBJECTPROXYADAPTER_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_CACHEDDESCRIBEDOBJECTPROXYADAPTER_HPP

#include "../DescribedToDom.hpp"
#include "../Proxy.hpp"
#include "../Proxy/ObjectProxy.hpp"
#include "ContextPartProxyAdapter.hpp"
#include "detail/normalizeMemberName.hpp"
#include <mrdocs/Dom.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <cstddef>
#include <format>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mrdocs {

// The adapter of a read-only `dom::Object` that projects the fields of a
// described `Context`. A script receives it as the parent of its `ctx`, under
// the keys the script and the host add (`dom::overlayObject(extras, object)`).
//
// The adapter owns a copy of the context (a handful of pointers, a string and
// a `dom::Object` handle) and projects the fields from that copy, so a script
// can keep the `ctx` of one transform and read it in the next one. That copy is
// also the object that two proxies are compared by. Once the state is not
// valid, any use of a field is an error.
//
// A script reads `ctx.config` over and over, so the values of the fields are
// built once, with the object. It has no `$meta` key: it is not a corpus object
// whose type a script needs to tell.
template <class Context>
class CachedDescribedObjectProxyAdapter
{
    std::shared_ptr<ProxyState const> state_;
    std::shared_ptr<Context const> context_;
    std::vector<std::pair<std::string, dom::Value>> fields_;

public:
    explicit
    CachedDescribedObjectProxyAdapter(
        Context const& context,
        std::shared_ptr<ProxyState const> state)
        : state_(std::move(state))
        , context_(std::make_shared<Context const>(context))
    {
        dom::Object const described =
            describedToDom(*context_, state_).getObject();
        describe::for_each_member<Context>([&](auto d)
            {
                std::string key = dom::detail::normalizeMemberName(d.name);
                dom::Value value = described.get(key);
                if (value.isObject())
                {
                    value = dom::newObject<ObjectProxy<ContextPartProxyAdapter>>(
                        ContextPartProxyAdapter(
                            state_, std::format("ctx.{}", key),
                            value.getObject()));
                }
                fields_.emplace_back(std::move(key), std::move(value));
            });
    }

    std::string_view
    name() const
    {
        return "ctx";
    }

    Context const*
    object() const
    {
        return context_.get();
    }

    std::shared_ptr<ProxyState const> const&
    state() const
    {
        return state_;
    }

    dom::Value
    get(Context const&, std::string_view const key) const
    {
        for (auto const& [name, value] : fields_)
        {
            if (name == key)
            {
                return value;
            }
        }
        return {};
    }

    bool
    exists(Context const& context, std::string_view const key) const
    {
        return !get(context, key).isUndefined();
    }

    std::size_t
    size(Context const&) const
    {
        return fields_.size();
    }

    bool
    visit(
        Context const&,
        std::function<bool(dom::String, dom::Value)> const& fn) const
    {
        for (auto const& [name, value] : fields_)
        {
            MRDOCS_CHECK_OR(fn(dom::String(name), value), false);
        }
        return true;
    }
};

// A context is any described class
static_assert(object_proxy_adapter<
    CachedDescribedObjectProxyAdapter<RecordSymbol>>);

} // mrdocs

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_CACHEDDESCRIBEDOBJECTPROXYADAPTER_HPP
