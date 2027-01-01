//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefIdentifier.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefSpaces.hpp"

namespace mrdocs::detail {

ParseResult
parse(
    char const* first,
    char const* const last,
    ParsedRefIdentifier& value,
    ParsedRefIdentifier::Options const options)
{
    // https://en.cppreference.com/w/cpp/language/identifiers
    ParsedRefSpaces spaces;
    first = parse(first, last, spaces).ptr;
    if (first == last)
    {
        return failure(first, "end of string: expected identifier");
    }
    if (options.AllowDisambiguator)
    {
        if (char const* const end = keywordEnd(first, last, "template"))
        {
            first = parse(end, last, spaces).ptr;
        }
    }
    if (first == last || !isIdentifierStart(*first))
    {
        return failure(first, "invalid identifier start character");
    }
    char const* end = first + 1;
    while (end != last && isIdentifierContinuation(*end))
    {
        ++end;
    }
    value.Name = std::string_view(first, end - first);
    return parsed(end);
}

} // mrdocs::detail
