//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_CHILDACCESSOR_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_CHILDACCESSOR_HPP

#include "../../../Support/ValueAccessor.hpp"
#include "DynamicAccessor.hpp"
#include <concepts>
#include <functional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace mrdocs::detail {

/*  Finds a child of the value of another accessor.

    `makeChildAccessor` makes it.
*/
template <class Parent, std::invocable<Parent&> ChildGetter>
class ChildAccessor
{
    using Child = std::remove_pointer_t<
        std::invoke_result_t<ChildGetter const&, Parent&>>;

    DynamicAccessor<Parent> parent_;
    ChildGetter getChild_;

public:
    ChildAccessor(DynamicAccessor<Parent> parent, ChildGetter getChild)
        : parent_(std::move(parent))
        , getChild_(std::move(getChild))
    {
    }

    Child const*
    read() const
    {
        Parent const* const parent = parent_.read();
        return parent ? getChild_(*parent) : nullptr;
    }

    void
    write(std::function<void(Child&)> const& change) const
    {
        parent_.write([&](Parent& parent)
        {
            Child* const child = getChild_(parent);
            if (!child)
            {
                throw std::runtime_error("the value has no such child");
            }
            change(*child);
        });
    }
};

/*  Return an accessor of a child of the value that another accessor finds.

        // `function` is a DynamicAccessor<Function>
        DynamicAccessor<Param> const first = makeChildAccessor(
            function, [](auto& parent) { return &parent.params[0]; });

        first.read();  // finds the function, and then its first parameter

    The new accessor is dynamic too. Each read finds the parent again, and then
    calls `getChild`. A write goes through the write of the parent. The result
    can have children of its own.

    `getChild` takes the parent, `const` or not, and returns a pointer to the
    child, or `nullptr` when the child is missing.
*/
template <class T, std::invocable<T&> ChildGetter>
auto
makeChildAccessor(DynamicAccessor<T> const& parent, ChildGetter getChild)
{
    using Child = std::remove_pointer_t<
        std::invoke_result_t<ChildGetter const&, T&>>;
    return DynamicAccessor<Child>(
        ChildAccessor<T, ChildGetter>(parent, std::move(getChild)));
}

static_assert(value_accessor<DynamicAccessor<std::string>>);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_CHILDACCESSOR_HPP
