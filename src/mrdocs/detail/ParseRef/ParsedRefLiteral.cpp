//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefLiteral.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include <string_view>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefLiteral&,
    ParsedRefLiteral::Options const options)
{
    if (first == last || (*first != '\'' && *first != '"'))
    {
        return mismatch(first);
    }
    char const quote = *first;
    char const* const begin =
        options.TextBegin ? options.TextBegin : first;
    // A `'` right after a word separates digits, as in `1'000` and `0x1'F`,
    // unless the word is the prefix of a literal, as in `u8'a'`
    if (quote == '\'' && first != begin && isIdentifierContinuation(first[-1]))
    {
        char const* word = first - 1;
        while (word != begin && first - word < 3 &&
            isIdentifierContinuation(word[-1]))
        {
            --word;
        }
        std::string_view const before(word, first - word);
        if (before != "u8" && before != "u" && before != "U" && before != "L")
        {
            return parsed(first + 1);
        }
    }
    for (char const* it = first + 1; it < last; ++it)
    {
        if (*it == '\\')
        {
            ++it;
        }
        else if (*it == quote)
        {
            return parsed(it + 1);
        }
    }
    return mismatch(first);
}

} // mrdocs::detail
