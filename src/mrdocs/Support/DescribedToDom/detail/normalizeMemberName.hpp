//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_NORMALIZEMEMBERNAME_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_NORMALIZEMEMBERNAME_HPP

#include <string>
#include <string_view>

namespace mrdocs::dom::detail {

/*  Return the DOM key of a described member: `Name` gives `name`, and `IsConst` gives `isConst`. */
inline
std::string
normalizeMemberName(std::string_view name)
{
    std::string out(name);
    if (!out.empty() && out[0] >= 'A' && out[0] <= 'Z')
    {
        out[0] = static_cast<char>(out[0] - 'A' + 'a');
    }
    return out;
}

} // mrdocs::dom::detail

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_NORMALIZEMEMBERNAME_HPP
