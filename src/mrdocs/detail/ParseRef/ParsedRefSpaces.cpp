//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefSpaces.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"

namespace mrdocs::detail {

ParseResult
parse(
    char const* first,
    char const* const last,
    ParsedRefSpaces&)
{
    while (first != last && isSpace(*first))
    {
        ++first;
    }
    return parsed(first);
}

} // mrdocs::detail
