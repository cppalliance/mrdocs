//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefBrackets.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefLiteral.hpp"
#include <string_view>
#include <vector>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefBrackets&,
    ParsedRefBrackets::Options const options)
{
    constexpr std::string_view openers = "([{";
    constexpr std::string_view closers = ")]}";
    if (first == last || openers.find(*first) == std::string_view::npos)
    {
        return mismatch(first);
    }
    if (options.SameKindOnly)
    {
        char const open = *first;
        char const close = closers[openers.find(open)];
        std::size_t depth = 0;
        for (char const* it = first; it != last; ++it)
        {
            if (*it == open)
            {
                ++depth;
            }
            else if (*it == close && --depth == 0)
            {
                return parsed(it + 1);
            }
        }
        return mismatch(first);
    }
    std::vector<char const*> open = {first};
    char const* it = first + 1;
    while (it != last)
    {
        if (openers.find(*it) != std::string_view::npos)
        {
            open.push_back(it++);
            continue;
        }
        if (isQuote(*it))
        {
            ParsedRefLiteral literal;
            if (ParseResult const read = parse(it, last, literal, {first}))
            {
                it = read.ptr;
                continue;
            }
        }
        std::size_t const closer = closers.find(*it++);
        if (closer == std::string_view::npos)
        {
            continue;
        }
        if (*open.back() != openers[closer])
        {
            break;
        }
        open.pop_back();
        if (open.empty())
        {
            return parsed(it);
        }
    }
    return mismatch(first);
}

} // mrdocs::detail
