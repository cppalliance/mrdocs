//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_ISPRESENTINDOM_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_ISPRESENTINDOM_HPP

#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <mrdocs/Support/TypeTraits/TypeTraits.hpp>
#include <string>
#include <type_traits>

namespace mrdocs::dom::detail {

/*  Return whether a member with this value is in the DOM object of its class.

    @code{.cpp}
    struct Param
    {
        std::string Name;
        Optional<std::string> Default;
        bool IsPack = false;
    };
    MRDOCS_DESCRIBE_STRUCT(Param, (), (Name, Default, IsPack))
    @endcode
    The object of `Param{"width"}` has the keys `name` and `isPack`. It has no
    `default`, because that member is empty.

    @li `Optional`: `true` when it has a value.
    @li `std::string`: `true` when it is not empty.
    @li A described enum: `false` for the enumerator that means that there is no
        value, such as `AccessKind::None`.
    @li A described class: `true` when at least one of its members is present.
    @li Anything else, such as an `int`, a `bool` or a `std::vector`: always
        `true`.
*/
template <class T>
bool
isPresentInDom(T const& value)
{
    if constexpr (mrdocs::specialization_of<T, mrdocs::Optional>)
    {
        return value.has_value();
    }
    else if constexpr (std::is_same_v<T, std::string>)
    {
        return !value.empty();
    }
    else if constexpr (mrdocs::describe::has_undefined_enumerator<T>)
    {
        return value != mrdocs::describe::undefined_enumerator<T>;
    }
    else if constexpr (mrdocs::describe::has_describe_members<T>::value)
    {
        bool anyPresent = false;
        mrdocs::describe::for_each_member<T>(
            [&](auto d)
            {
                if (isPresentInDom(value.*d.pointer))
                {
                    anyPresent = true;
                }
            });
        return anyPresent;
    }
    else
    {
        return true;
    }
}

} // mrdocs::dom::detail

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_ISPRESENTINDOM_HPP
