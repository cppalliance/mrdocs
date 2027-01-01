//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_APPENDBASECLASSNAMES_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_APPENDBASECLASSNAMES_HPP

#include <mrdocs/Dom.hpp>
#include <mrdocs/Support/Demangle.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <string>
#include <type_traits>

namespace mrdocs::dom::detail {

/*  Append the names of the base classes of a described class, and of their base classes.

    @code{.cpp}
    struct Shape {};
    MRDOCS_DESCRIBE_STRUCT(Shape, (), ())
    struct Circle : Shape {};
    MRDOCS_DESCRIBE_STRUCT(Circle, (Shape), ())
    struct Disk : Circle {};
    MRDOCS_DESCRIBE_STRUCT(Disk, (Circle), ())
    @endcode
    For `Disk`, it appends `Circle` and `Shape`. A template can then check
    `contains $meta.bases "Shape"`.
*/
template <typename T>
void
appendBaseClassNames(mrdocs::dom::Array& out)
{
    if constexpr (mrdocs::describe::has_describe_bases<T>::value)
    {
        mrdocs::describe::for_each(
            mrdocs::describe::describe_bases<T>{},
            [&](auto const& descriptor)
            {
                using BaseType =
                    typename std::decay_t<decltype(descriptor)>::type;
                out.push_back(std::string(
                    mrdocs::unqualifiedTypeName<BaseType>()));
                appendBaseClassNames<BaseType>(out);
            });
    }
}

} // mrdocs::dom::detail

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_APPENDBASECLASSNAMES_HPP
