//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DETAIL_POINTERACCESSOR_HPP
#define MRDOCS_LIB_SUPPORT_DETAIL_POINTERACCESSOR_HPP

#include "../ValueAccessor.hpp"
#include <mrdocs/Support/Error/Assert.hpp>
#include <concepts>
#include <functional>
#include <string>
#include <type_traits>

namespace mrdocs::detail {

/*  The accessor of a value that a proxy reads and writes in place, through a pointer.

    It is the simplest `value_accessor`: every read and write goes to the
    same object. An accessor of a `const` value is read-only, and the proxies
    throw on a write.

    @tparam T The type of the value, `const` for a read-only accessor.
*/
template <class T>
class PointerAccessor
{
    static_assert(std::is_object_v<T>);

    T* value_ = nullptr;

public:
    /*  The type of the value. */
    using value_type = T;

    /*  Whether a proxy may change the value. */
    static constexpr bool writable = !std::is_const_v<T>;

    /*  Construct the accessor of a value, or of nothing for a null pointer.

        @param value The value, which must outlive the accessor, or null.
    */
    explicit
    PointerAccessor(T* value) noexcept
        : value_(value)
    {
    }

    /*  Return a pointer to the value, or null.
    */
    T*
    read() const noexcept
    {
        return value_;
    }

    /*  Run a change on the value.

        @param f The change, called once with the value.
    */
    template <class F>
    requires writable
    void
    write(F&& f) const
    {
        MRDOCS_ASSERT(value_);
        std::invoke(f, *value_);
    }
};

/*  Return the accessor of a child of the value of another accessor.

    @code{.cpp}
    struct Param { std::string name; };
    struct Function { std::vector<Param> params; };

    Function draw{{Param{"width"}}};
    PointerAccessor<Function> const function(&draw);
    PointerAccessor<Param> const first = makeChildAccessor(
        function, [](Function& parent) { return &parent.params[0]; });
    assert(first.read() == &draw.params[0]);
    @endcode

    It calls `getChild` once, so the child must keep its address as long as the
    accessor is in use.

    @param parent The accessor of the parent.
    @param getChild A function that takes the parent and returns a pointer to
    the child, or `nullptr` when the child is missing.
*/
template <class T, std::invocable<T&> ChildGetter>
auto
makeChildAccessor(PointerAccessor<T> const& parent, ChildGetter getChild)
{
    using Child = std::remove_pointer_t<std::invoke_result_t<ChildGetter&, T&>>;
    T* const value = parent.read();
    return PointerAccessor<Child>(value ? getChild(*value) : nullptr);
}

static_assert(value_accessor<PointerAccessor<std::string>>);
static_assert(value_accessor<PointerAccessor<std::string const>>);

} // mrdocs::detail

#endif // MRDOCS_LIB_SUPPORT_DETAIL_POINTERACCESSOR_HPP
