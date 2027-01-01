//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefOperatorToken.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include <string_view>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefOperatorToken&,
    ParsedRefOperatorToken::Options const options)
{
    for (std::string_view const token: {"<=>", "<<", "<="})
    {
        if (startsWith(first, last, token))
        {
            return parsed(first + token.size());
        }
    }
    if (!startsWith(first, last, "->"))
    {
        return mismatch(first);
    }
    char const* next = first + 2;
    while (next != last && isSpace(*next))
    {
        ++next;
    }
    char const* const begin =
        options.TextBegin ? options.TextBegin : first;
    std::string_view const before(begin, first - begin);
    bool const isArrow = next != last &&
        (isIdentifierStart(*next) || *next == '~' || *next == '*' ||
         *next == '>' || (*next == ',' && before.ends_with("operator")));
    return isArrow ? parsed(first + 2) : mismatch(first);
}

} // mrdocs::detail
