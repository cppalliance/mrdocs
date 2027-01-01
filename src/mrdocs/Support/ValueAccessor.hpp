//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_VALUEACCESSOR_HPP
#define MRDOCS_LIB_SUPPORT_VALUEACCESSOR_HPP

#include <concepts>
#include <memory>

namespace mrdocs {

/** A `getChild` function that returns the value itself.

    The concept below uses it to check `makeChildAccessor`.
*/
struct WholeValue
{
    /// Return a pointer to the value.
    template <class T>
    T*
    operator()(T& value) const noexcept
    {
        return std::addressof(value);
    }
};

/** Satisfied for the type of an object that reads and writes one value for a proxy.

    A script changes a parameter of a function of the corpus:

    @code{.js}
    draw.params[0].name = "r";
    @endcode

    Each object on the way holds an accessor. The one of `draw` holds the ID
    of the function, and `params` and `[0]` each make the accessor of a child.
    The assignment writes the name through the last one, which runs
    `Corpus::modify`. A pointer to the parameter would skip `Corpus::modify`,
    and it would dangle once the script deletes `draw`.

    # Operations
    @li `read()` returns a pointer to the value, or null when it is gone.
    @li `write(f)` calls `f` with the value, which `f` can change. Only a
    writable accessor has it.
    @li `makeChildAccessor(accessor, getChild)` returns the accessor of a child
    of the value. `getChild` takes the value and returns a pointer to the child.

    The type also has `value_type`, the type of the value, and `writable`,
    which tells whether a proxy may change it.
*/
template <class P>
concept value_accessor =
    requires(P const& accessor)
    {
        typename P::value_type;
        requires std::same_as<decltype(P::writable), bool const>;
        { accessor.read() } -> std::convertible_to<typename P::value_type const*>;
        typename decltype(
            makeChildAccessor(accessor, WholeValue{}))::value_type;
    } &&
    (!P::writable || requires(
        P const& accessor, void (*change)(typename P::value_type&))
    {
        accessor.write(change);
    });

} // mrdocs

#endif // MRDOCS_LIB_SUPPORT_VALUEACCESSOR_HPP
