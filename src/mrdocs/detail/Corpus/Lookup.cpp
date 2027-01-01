//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "Lookup.hpp"
#include "../ParseRef/ParseRefChars.hpp"
#include <mrdocs/Support/String/String.hpp>
#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace mrdocs::detail {

std::string_view
removeConstVolatile(std::string_view text)
{
    text = trim(text, " ");
    for (bool changed = true; changed; )
    {
        changed = false;
        for (std::string_view const word: {std::string_view("const"),
                                           std::string_view("volatile")})
        {
            if (text.size() > word.size() && text.starts_with(word) &&
                !isIdentifierContinuation(text[word.size()]))
            {
                text.remove_prefix(word.size());
                changed = true;
            }
            else if (text.size() > word.size() && text.ends_with(word) &&
                !isIdentifierContinuation(text[text.size() - word.size() - 1]))
            {
                text.remove_suffix(word.size());
                changed = true;
            }
            text = trim(text, " ");
        }
    }
    return text;
}

bool
isSameIgnoringOptionalSpaces(std::string_view a, std::string_view b) noexcept
{
    char previous = ' ';
    for (;;)
    {
        std::size_t const atA = a.find_first_not_of(' ');
        std::size_t const atB = b.find_first_not_of(' ');
        if (atA == std::string_view::npos || atB == std::string_view::npos)
        {
            return atA == atB;
        }
        char const next = a[atA];
        bool const separates = isIdentifierContinuation(previous) &&
            isIdentifierContinuation(next);
        if (next != b[atB] || (separates && (atA == 0) != (atB == 0)))
        {
            return false;
        }
        previous = next;
        a.remove_prefix(atA + 1);
        b.remove_prefix(atB + 1);
    }
}

std::string
removeScopeFromNames(
    std::string_view const arguments,
    std::string_view const scope)
{
    std::string result;
    char previous = ' ';
    for (std::size_t i = 0; i < arguments.size(); )
    {
        // The longest part of `scope`, from its start, that the name starts with
        std::string_view around = scope;
        bool const startsName =
            isIdentifierContinuation(arguments[i]) &&
            !isIdentifierContinuation(previous) && previous != ':';
        while (startsName && !around.empty() &&
            !(arguments.substr(i).starts_with(around) &&
              arguments.substr(i + around.size()).starts_with("::")))
        {
            std::size_t const last = around.rfind("::");
            around = around.substr(
                0, last == std::string_view::npos ? 0 : last);
        }
        if (startsName && !around.empty())
        {
            i += around.size() + 2;
        }
        previous = i < arguments.size() ? arguments[i] : ' ';
        result += arguments.substr(i, 1);
        ++i;
    }
    return result;
}

bool
entryDocumentsSymbol(
    TemplateSignature const& symbolSignature,
    TemplateSignature const& entrySignature)
{
    bool const isExplicit =
        entrySignature.primary && entrySignature.params.empty();
    if (symbolSignature.implicit)
    {
        return !isExplicit ||
            argumentsKey(
                {symbolSignature.args.begin(), symbolSignature.args.end()}) ==
            argumentsKey(
                {entrySignature.args.begin(), entrySignature.args.end()});
    }
    return symbolSignature.primary == entrySignature.primary &&
        (!entrySignature.primary ||
         symbolSignature.params.empty() == isExplicit);
}

} // mrdocs::detail
