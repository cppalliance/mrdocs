//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefTemplateArgumentList.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefSpaces.hpp"
#include "ParsedRefTemplateArgument.hpp"
#include <utility>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefTemplateArgumentList& value,
    ParsedRefContext const context)
{
    // https://en.cppreference.com/w/cpp/language/template_parameters#Template_arguments
    bool const isOperator = context.InTemplateArgument &&
        (startsWith(first, last, "<=") || startsWith(first, last, "<<"));
    if (isOperator || first == last || *first != '<')
    {
        return mismatch(first);
    }
    ParsedRefSpaces spaces;
    char const* it = parse(first + 1, last, spaces).ptr;
    ParsedRefTemplateArgumentList result;
    if (it != last && *it == '>')
    {
        value = std::move(result);
        return parsed(it + 1);
    }
    while (true)
    {
        ParsedRefTemplateArgument argument;
        ParseResult read = parse(it, last, argument, {context, true});
        if (!read)
        {
            // Nothing follows the `<` or the `,`
            return failureOr(std::move(read), it, "expected '>'");
        }
        result.Arguments.push_back(std::move(argument.Value));
        it = parse(read.ptr, last, spaces).ptr;
        if (it == last || *it != ',')
        {
            break;
        }
        it = parse(it + 1, last, spaces).ptr;
    }
    if (it == last || *it != '>')
    {
        return failure(it, "expected '>'");
    }
    value = std::move(result);
    return parsed(it + 1);
}

} // mrdocs::detail
