//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefCvQualifiers.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefSpaces.hpp"

namespace mrdocs::detail {

ParseResult
parse(
    char const* first,
    char const* const last,
    ParsedRefCvQualifiers& value)
{
    ParsedRefCvQualifiers result;
    ParsedRefSpaces spaces;
    while (true)
    {
        first = parse(first, last, spaces).ptr;
        bool matchedAny = false;
        if (char const* const end = keywordEnd(first, last, "const"))
        {
            if (result.IsConst)
            {
                return failure(end, "multiple 'const' qualifiers");
            }
            result.IsConst = true;
            matchedAny = true;
            first = end;
        }
        if (char const* const end = keywordEnd(first, last, "volatile"))
        {
            if (result.IsVolatile)
            {
                return failure(end, "multiple 'volatile' qualifiers");
            }
            result.IsVolatile = true;
            matchedAny = true;
            first = end;
        }
        if (!matchedAny)
        {
            break;
        }
    }
    value = result;
    return parsed(first);
}

} // mrdocs::detail
