//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefParenthesizedDeclarator.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefIdentifier.hpp"
#include "ParsedRefNestedNameSpecifier.hpp"
#include "ParsedRefSpaces.hpp"
#include <string_view>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefParenthesizedDeclarator&,
    ParsedRefContext const context)
{
    if (first == last || *first != '(')
    {
        return mismatch(first);
    }
    ParsedRefSpaces spaces;
    char const* it = parse(first + 1, last, spaces).ptr;
    if (it == last)
    {
        return mismatch(it);
    }
    if (startsWith(it, last, "..."))
    {
        it = parse(it + 3, last, spaces).ptr;
        return it != last && isIdentifierStart(*it)
            ? parsed(it)
            : mismatch(it);
    }
    if (std::string_view("*&([").find(*it) != std::string_view::npos)
    {
        return parsed(it);
    }
    if (!isIdentifierStart(*it) || startsWithTypeKeyword(it, last))
    {
        return mismatch(it);
    }
    ParsedRefIdentifier identifier;
    char const* const after =
        afterBlanks(parse(it, last, identifier).ptr, last);
    if (!context.InTemplateArgument && after != last &&
        (*after == ')' || *after == '(' || *after == '['))
    {
        return parsed(it);
    }
    // The declarator reads the arguments, so reading them here too would
    // double the time at each level of nesting
    ParsedRefNestedNameSpecifier scopes;
    ParseResult const read = parse(it, last, scopes, {false});
    if (read)
    {
        char const* const star = afterBlanks(read.ptr, last);
        if (star != last && *star == '*')
        {
            return parsed(it);
        }
    }
    return mismatch(it);
}

} // mrdocs::detail
