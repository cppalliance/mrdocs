//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefComponent.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefConversionOperator.hpp"
#include "ParsedRefIdentifier.hpp"
#include "ParsedRefOperator.hpp"
#include "ParsedRefSpaces.hpp"
#include "ParsedRefTemplateArgumentList.hpp"
#include <mrdocs/Metadata/TArg.hpp>
#include <string_view>
#include <utility>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefComponent& value)
{
    // https://en.cppreference.com/w/cpp/language/identifiers#Unqualified_identifiers
    ParsedRefSpaces spaces;
    char const* const start = parse(first, last, spaces).ptr;
    if (start == last)
    {
        return failure(start, "expected component name");
    }
    ParsedRefComponent result;
    char const* it = start;
    ParsedRefOperator operatorName;
    ParsedRefConversionOperator conversion;
    ParseResult named = parse(start, last, operatorName);
    if (named)
    {
        result.Operator = operatorName.Operator;
        result.Name = operatorName.Name;
        it = named.ptr;
    }
    else if (ParseResult converted = parse(start, last, conversion))
    {
        result.ConversionType = std::move(conversion.Type);
        it = converted.ptr;
    }
    else
    {
        // The first of the three readings that says what is wrong wins
        if (named.ec.reason() == mismatchReason)
        {
            named = std::move(converted);
        }
        char const* name = start;
        if (*name == '~')
        {
            name = parse(name + 1, last, spaces).ptr;
        }
        if (char const* const end = keywordEnd(name, last, "operator"))
        {
            return failureOr(
                std::move(named), end, "'operator' is an invalid identifier");
        }
        ParsedRefIdentifier identifier;
        ParseResult read = parse(name, last, identifier, {true});
        if (!read)
        {
            return named.ec.reason() == mismatchReason ? read : named;
        }
        result.Name = std::string_view(start, read.ptr - start);
        it = read.ptr;
    }
    char const* const open = afterBlanks(it, last);
    if (open != last && *open == '<')
    {
        result.HasTemplateArguments = true;
        ParsedRefTemplateArgumentList list;
        ParseResult read = parse(open, last, list);
        if (!read)
        {
            return failureOr(
                std::move(read), first, "expected template arguments");
        }
        result.TemplateArguments = std::move(list.Arguments);
        it = read.ptr;
    }
    value = std::move(result);
    return parsed(it);
}

} // mrdocs::detail
