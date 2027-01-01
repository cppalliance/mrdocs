//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefAngleBrackets.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefUnit.hpp"

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefAngleBrackets&)
{
    if (!opensAngle(first, last))
    {
        return mismatch(first);
    }
    std::size_t depth = 1;
    char const* it = first + 1;
    while (it != last)
    {
        if (opensAngle(it, last))
        {
            ++depth;
            ++it;
            continue;
        }
        if (isSpacedGreaterEqual(it, last, first))
        {
            it += 2;
            continue;
        }
        if (startsUnit(*it))
        {
            ParsedRefUnit unit;
            if (ParseResult const read = parse(it, last, unit, {first}))
            {
                it = read.ptr;
                continue;
            }
            if (isOpenBracket(*it))
            {
                break;
            }
        }
        else if (isCloseBracket(*it))
        {
            break;
        }
        if (*it++ == '>' && --depth == 0)
        {
            return parsed(it);
        }
    }
    return mismatch(first);
}

} // mrdocs::detail
