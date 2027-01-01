//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "DeclarationText.hpp"
#include "../../ParseRef/ParseRefChars.hpp"
#include "../../ParseRef/ParsedRefTemplateArgument.hpp"
#include <mrdocs/Support/String/String.hpp>
#include <utility>

namespace mrdocs::detail::tagfile {

namespace {

/*  Return true when a character opens a bracket an `=` or a `::` can hide inside.
*/
bool
opensBracket(char c)
{
    return c == '(' || c == '[' || c == '{' || c == '<';
}

/*  Return true when a character closes a bracket an `=` or a `::` can hide inside.
*/
bool
closesBracket(char c)
{
    return c == ')' || c == ']' || c == '}' || c == '>';
}

/*  Return the position of the first or the last `::` outside any bracket,
    or `npos`.

    # Example
    @code{.cpp}
    std::size_t const lastSplit =
        scopeSeparator("std::chrono::duration", true);
    std::size_t const firstSplit =
        scopeSeparator("std::chrono::duration", false);
    std::size_t const none = scopeSeparator("std", true);
    assert(lastSplit == 11);
    assert(firstSplit == 3);
    assert(none == std::string_view::npos);
    @endcode

    `splitScope` uses the last one to cut a name into its scope and its
    last component, and `splitOutermost` the first one to cut off the
    outermost name. A `::` inside a template argument list, as in
    `std::ratio<1, 2>::type`, is not a separator.

    # Complexity
    O(n) in the length n of `name`: the characters are read once, and
    the reading stops at the first separator when `last` is false.
*/
std::size_t
scopeSeparator(std::string_view const name, bool const last)
{
    int depth = 0;
    std::size_t split = std::string_view::npos;
    for (std::size_t i = 0; i + 1 < name.size(); ++i)
    {
        if (opensBracket(name[i]))
        {
            ++depth;
        }
        else if (closesBracket(name[i]))
        {
            --depth;
        }
        else if (depth == 0 && name[i] == ':' && name[i + 1] == ':')
        {
            split = i;
            if (!last)
            {
                break;
            }
            ++i;
        }
    }
    return split;
}

} // (anon)

Optional<Polymorphic<Type>>
parseType(std::string_view text)
{
    Expected<ParsedRefTemplateArgument> const argument =
        mrdocs::parse<ParsedRefTemplateArgument>(text);
    if (argument && argument->Value->isType())
    {
        return argument->Value->asType().Type;
    }
    return std::nullopt;
}

std::pair<std::string_view, std::string_view>
splitScope(std::string_view name)
{
    std::size_t const split = scopeSeparator(name, true);
    if (split == std::string_view::npos)
    {
        return {std::string_view(), name};
    }
    return {trim(name.substr(0, split)), trim(name.substr(split + 2))};
}

std::pair<std::string_view, std::string_view>
splitOutermost(std::string_view name)
{
    std::size_t const split = scopeSeparator(name, false);
    if (split == std::string_view::npos)
    {
        return {trim(name), std::string_view()};
    }
    return {trim(name.substr(0, split)), name.substr(split + 2)};
}

// The position of the first `=` outside any bracket, or `npos`.
std::size_t
topLevelEquals(std::string_view text)
{
    int depth = 0;
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (opensBracket(text[i]))
        {
            ++depth;
        }
        else if (closesBracket(text[i]))
        {
            --depth;
        }
        else if (text[i] == '=' && depth == 0)
        {
            return i;
        }
    }
    return std::string_view::npos;
}

// The name of a symbol: the last identifier of a declaration.
std::string_view
lastIdentifier(std::string_view text)
{
    std::size_t end = text.size();
    while (end > 0 && !isIdentifierContinuation(text[end - 1]))
    {
        --end;
    }
    std::size_t begin = end;
    while (begin > 0 && isIdentifierContinuation(text[begin - 1]))
    {
        --begin;
    }
    return text.substr(begin, end - begin);
}

} // mrdocs::detail::tagfile
