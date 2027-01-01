//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefArrayBounds.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefBrackets.hpp"
#include "ParsedRefSpaces.hpp"
#include <mrdocs/Support/String/String.hpp>
#include <string_view>
#include <utility>
#include <limits>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefArrayBounds& value)
{
    if (first == last || *first != '[')
    {
        return mismatch(first);
    }
    ParsedRefArrayBounds result;
    char const* const expression = first + 1;
    ParsedRefSpaces spaces;
    char const* it = parse(expression, last, spaces).ptr;
    if (it != last && *it == ']')
    {
        value = std::move(result);
        return parsed(it + 1);
    }
    if (it != last && isDigit(*it))
    {
        std::uint64_t number = 0;
        bool fits = true;
        while (it != last && isDigit(*it))
        {
            std::uint64_t const digit = *it - '0';
            fits = fits &&
                number <=
                    (std::numeric_limits<std::uint64_t>::max() - digit) / 10;
            number = number * 10 + digit;
            ++it;
        }
        char const* const close = afterBlanks(it, last);
        if (close != last && *close == ']')
        {
            if (fits)
            {
                result.Bounds.Value = number;
            }
            result.Bounds.Written =
                trim(std::string_view(expression, it - expression));
            value = std::move(result);
            return parsed(close + 1);
        }
    }
    ParsedRefBrackets brackets;
    ParseResult const read = parse(first, last, brackets, {true});
    if (!read)
    {
        return failure(first, "expected ']' in array declarator");
    }
    result.Bounds.Written =
        trim(std::string_view(expression, read.ptr - expression - 1));
    value = std::move(result);
    return read;
}

} // mrdocs::detail
