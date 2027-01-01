//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "TemplateArguments.hpp"
#include "../../ParseRef/ParseRefChars.hpp"
#include <cctype>
#include <string_view>
#include <vector>

namespace mrdocs::detail {

std::vector<std::string_view>
tokensOf(std::string_view const text)
{
    std::vector<std::string_view> tokens;
    for (std::size_t i = 0; i < text.size();)
    {
        if (std::isspace(static_cast<unsigned char>(text[i])))
        {
            ++i;
            continue;
        }
        std::size_t end = i + 1;
        if (isIdentifierContinuation(text[i]))
        {
            while (end < text.size() && isIdentifierContinuation(text[end]))
            {
                ++end;
            }
        }
        else if (text.substr(i).starts_with("::"))
        {
            end = i + 2;
        }
        std::string_view const token = text.substr(i, end - i);
        i = end;
        bool const isGlobal = token == "::" && (tokens.empty() ||
            (tokens.back() != ">" &&
             !isIdentifierContinuation(tokens.back().front())));
        if (token != "template" && !isGlobal)
        {
            tokens.push_back(token);
        }
    }
    return tokens;
}

} // mrdocs::detail
