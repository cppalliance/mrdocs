//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefUnit.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefBrackets.hpp"
#include "ParsedRefLiteral.hpp"
#include "ParsedRefOperatorToken.hpp"

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefUnit&,
    ParsedRefUnit::Options const options)
{
    if (first == last || !startsUnit(*first))
    {
        return mismatch(first);
    }
    if (startsOperatorToken(*first))
    {
        ParsedRefOperatorToken token;
        return parse(first, last, token, {options.TextBegin});
    }
    if (isQuote(*first))
    {
        ParsedRefLiteral literal;
        return parse(first, last, literal, {options.TextBegin});
    }
    ParsedRefBrackets brackets;
    return parse(first, last, brackets);
}

} // mrdocs::detail
