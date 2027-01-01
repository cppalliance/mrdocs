//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefPointerAnnotations.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefSpaces.hpp"
#include <string_view>

namespace mrdocs::detail {

ParseResult
parse(
    char const* first,
    char const* const last,
    ParsedRefPointerAnnotations&)
{
    ParsedRefSpaces spaces;
    while (true)
    {
        char const* const word = parse(first, last, spaces).ptr;
        char const* end = nullptr;
        for (std::string_view const annotation:
             {"__restrict", "__restrict__", "restrict", "_Nonnull",
              "_Nullable", "_Null_unspecified"})
        {
            end = end ? end : keywordEnd(word, last, annotation);
        }
        if (!end)
        {
            return parsed(first);
        }
        first = end;
    }
}

} // mrdocs::detail
