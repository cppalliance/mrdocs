//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_PROXYMETAOBJECT_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_PROXYMETAOBJECT_HPP

#include "appendBaseClassNames.hpp"
#include <mrdocs/Dom.hpp>
#include <mrdocs/Support/Demangle.hpp>
#include <string>
#include <utility>

namespace mrdocs::dom::detail {

/*  Return the `$meta` object exposed for every proxied type `T`.

    It carries the type identity a template routes on:

    @li `type`: the unqualified C++ type name, e.g. `"FunctionSymbol"`.
    @li `bases`: the recursive base class names, e.g. `["Symbol"]`,
        letting a template test `contains $meta.bases "Symbol"`.

    Both are compile-time constant for a given `T`, so the object is
    built once per instantiation and cached; each call returns the same
    shared handle instead of allocating a fresh object.

    @tparam T The described type whose `$meta` to build.
    @return The shared `$meta` object for `T`.
*/
template <typename T>
mrdocs::dom::Object
proxyMetaObject()
{
    static mrdocs::dom::Object const meta = []
    {
        mrdocs::dom::Object m;
        m.set("type", std::string(mrdocs::unqualifiedTypeName<T>()));
        mrdocs::dom::Array bases;
        appendBaseClassNames<T>(bases);
        m.set("bases", std::move(bases));
        return m;
    }();
    return meta;
}

} // mrdocs::dom::detail

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_PROXYMETAOBJECT_HPP
