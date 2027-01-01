//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefClosingAngle.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefAngleBrackets.hpp"
#include "ParsedRefUnit.hpp"

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefClosingAngle&)
{
    if (!startsWith(first, last, ">="))
    {
        return mismatch(first);
    }
    bool afterComma = false;
    bool hasDefault = false;
    char const* it = first + 2;
    while (it != last)
    {
        if (isSpacedGreaterEqual(it, last, first))
        {
            it += 2;
            continue;
        }
        if (startsWith(it, last, "==") || startsWith(it, last, "!="))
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
            if (*it == '<')
            {
                ParsedRefAngleBrackets angled;
                ParseResult const read = parse(it, last, angled);
                if (!read)
                {
                    break;
                }
                it = read.ptr;
                continue;
            }
        }
        else if (isCloseBracket(*it))
        {
            break;
        }
        char const c = *it++;
        if (c == '>' && !(afterComma && hasDefault))
        {
            return parsed(it);
        }
        if (c == ',')
        {
            afterComma = true;
            hasDefault = false;
        }
        hasDefault = hasDefault || c == '=';
    }
    return mismatch(first);
}

} // mrdocs::detail
