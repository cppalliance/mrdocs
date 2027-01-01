//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefDefaultArgument.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefAngleBrackets.hpp"
#include "ParsedRefBrackets.hpp"
#include "ParsedRefLiteral.hpp"
#include "ParsedRefSpaces.hpp"

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefDefaultArgument&)
{
    if (first == last || *first != '=')
    {
        return mismatch(first);
    }
    char const* it = first + 1;
    if (it != last && *it == '=')
    {
        return mismatch(it);
    }
    ParsedRefSpaces spaces;
    it = parse(it, last, spaces).ptr;
    if (it != last && (*it == ',' || *it == ')'))
    {
        return mismatch(it);
    }
    // Cleared by the first `<` with no `>`, so that no later one is read to
    // the end of the text again
    bool opensLists = true;
    while (it != last)
    {
        if (*it == ',' || *it == ')')
        {
            return parsed(it);
        }
        // A `<` opens a list here only right after a name, so that the one
        // of `n < 0` is an operator
        bool const afterName = isIdentifierContinuation(it[-1]);
        if (isQuote(*it))
        {
            ParsedRefLiteral literal;
            if (ParseResult const read = parse(it, last, literal, {first}))
            {
                it = read.ptr;
                continue;
            }
        }
        else if (isOpenBracket(*it))
        {
            ParsedRefBrackets bracketed;
            ParseResult const read = parse(it, last, bracketed);
            if (!read)
            {
                return mismatch(it);
            }
            it = read.ptr;
            continue;
        }
        else if (opensLists && afterName && opensAngle(it, last))
        {
            ParsedRefAngleBrackets angled;
            if (ParseResult const read = parse(it, last, angled))
            {
                it = read.ptr;
                continue;
            }
            // This `<` is an operator, as in `i<n`
            opensLists = false;
        }
        // A closing bracket that the argument did not open, or a literal that
        // nothing closes
        if (isCloseBracket(*it) || isQuote(*it))
        {
            return mismatch(it);
        }
        ++it;
    }
    return mismatch(it);
}

} // mrdocs::detail
