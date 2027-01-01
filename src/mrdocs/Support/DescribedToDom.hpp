//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_HPP

#include "Proxy.hpp"
#include "detail/DescribedToDom.hpp"
#include "detail/PointerAccessor.hpp"
#include <mrdocs/Dom.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <memory>

namespace mrdocs {

/** Project a value of a described C++ type into a `dom::Value`.

    The result reads and writes `value` in place, so `value` must outlive
    it, or the time the state is valid. A `const` value gives a read-only view.

    @code{.cpp}
    struct Widget { std::string Name; int Width = 0; };
    MRDOCS_DESCRIBE_STRUCT(Widget, (), (Name, Width))

    Widget w;
    describedToDom(w).getObject().set("name", "renamed");
    assert(w.Name == "renamed");
    @endcode

    @param value The value.
    @param state The state that the proxies of the result share.
*/
template <class T>
dom::Value
describedToDom(
    T& value,
    std::shared_ptr<ProxyState const> const& state =
        ProxyState::alwaysValid())
{
    return detail::accessorToDom(
        detail::PointerAccessor<T>(std::addressof(value)), state);
}

/** Convert any described value to a `dom::Value` via the `valueFrom` idiom.

    Lets `dom::valueFrom(obj)` produce the DOM view for any
    described type, so callers use the standard dom conversion point
    instead of naming `DescribedObjectProxyAdapter`/`describedToDom`
    directly. It simply forwards to @ref describedToDom.

    @param v The output value.
    @param obj The described value to convert (its constness is kept, so
               a `const` object yields a read-only view).
*/
template <class T>
    requires describe::has_describe_members<T>::value
void
tag_invoke(dom::ValueFromTag, dom::Value& v, T const& obj)
{
    v = describedToDom(obj);
}

} // mrdocs

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_HPP
