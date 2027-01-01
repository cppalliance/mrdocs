//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefExpression.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefAngleBrackets.hpp"
#include "ParsedRefClosingAngle.hpp"
#include "ParsedRefUnit.hpp"
#include <optional>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefExpression&,
    ParsedRefExpression::Options const options)
{
    // Every `>=` of one expression has the same answer, so it is asked once
    std::optional<bool> closes;
    char const* it = first;
    while (it != last)
    {
        if (isSpacedGreaterEqual(it, last, first))
        {
            if (options.InParameter)
            {
                if (!closes)
                {
                    ParsedRefClosingAngle closing;
                    closes = static_cast<bool>(parse(it, last, closing));
                }
                if (!*closes)
                {
                    return parsed(it);
                }
            }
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
                return mismatch(it);
            }
        }
        if (*it == ',' || *it == '>')
        {
            return parsed(it);
        }
        if (isCloseBracket(*it))
        {
            return mismatch(it);
        }
        if (*it == '<')
        {
            ParsedRefAngleBrackets angled;
            ParseResult const list = parse(it, last, angled);
            if (!list)
            {
                return mismatch(it);
            }
            it = list.ptr;
        }
        else
        {
            ++it;
        }
    }
    return mismatch(last);
}

} // mrdocs::detail
