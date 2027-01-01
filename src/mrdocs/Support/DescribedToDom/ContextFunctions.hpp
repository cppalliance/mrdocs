//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_CONTEXTFUNCTIONS_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_CONTEXTFUNCTIONS_HPP

#include "../Proxy.hpp"
#include <mrdocs/Dom.hpp>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace mrdocs {

// Return the state that every part of a `ctx` shares, `ctx.corpus` included. The
// code that runs a script callback invalidates it at the end.
//
// A script can keep `ctx` or a part of it, and use it after that:
//
//     let kept;
//     mrdocs.register_generator("one", (ctx) => { kept = ctx.output; });
//     mrdocs.register_generator("two", (ctx) => { kept.write("a.txt", ""); });
//
// The last line is an error that says what to do. `reason` is what ended the
// callbacks, such as "its generator has ended".
inline
std::shared_ptr<ProxyState>
makeContextState(std::string_view const reason)
{
    return std::make_shared<ProxyState>(std::format(
        "this ctx is no longer valid, because {}. Use the ctx that this "
        "callback receives. To pass a symbol from one callback to another, "
        "keep its ID. To pass anything else, keep a copy of it.",
        reason));
}

// Return a function of `ctx` that is an error once the `ctx` is not valid.
inline
dom::Function
makeContextFunction(
    std::shared_ptr<ProxyState const> state,
    std::string name,
    dom::Function wrappedFunction)
{
    return dom::makeVariadicInvocable(
        [state = std::move(state),
         name = std::move(name),
         wrappedFunction = std::move(wrappedFunction)](dom::Array const& args)
            -> dom::Expected<dom::Value>
        {
            state->requireValid(name);
            return wrappedFunction.impl()->call(args);
        });
}

// Return an object of functions, such as `ctx.report`, with each of them made
// by `makeContextFunction`.
inline
dom::Object
makeContextFunctions(
    std::shared_ptr<ProxyState const> const& state,
    std::string_view const name,
    dom::Object const& wrappedFunctions)
{
    dom::Object result;
    wrappedFunctions.visit(
        [&](dom::String const& key, dom::Value const& wrappedFunction)
        {
            result.set(key, makeContextFunction(
                state, std::format("{}.{}", name, key.get()),
                wrappedFunction.getFunction()));
            return true;
        });
    return result;
}

} // mrdocs

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_CONTEXTFUNCTIONS_HPP
