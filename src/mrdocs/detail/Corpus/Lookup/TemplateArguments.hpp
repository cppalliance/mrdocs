//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_TEMPLATEARGUMENTS_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_TEMPLATEARGUMENTS_HPP

#include <string_view>
#include <vector>

namespace mrdocs::detail {

/*  Return the tokens of a C++ type or expression.

    `::a<int>::template b<c>` gives `a`, `<`, `int`, `>`, `::`, `b`, `<`,
    `c` and `>`. The keyword `template` and the global `::` are left out.
*/
std::vector<std::string_view>
tokensOf(std::string_view text);

} // mrdocs::detail

#endif
