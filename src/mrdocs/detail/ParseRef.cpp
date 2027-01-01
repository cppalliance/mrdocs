//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParseRef/ParseRefChars.hpp"
#include "ParseRef/ParseRefResult.hpp"
#include "ParseRef/ParsedRefComponent.hpp"
#include "ParseRef/ParsedRefFunctionSuffix.hpp"
#include "ParseRef/ParsedRefSpaces.hpp"
#include <mrdocs/detail/ParseRef.hpp>
#include <utility>

namespace mrdocs::detail {

// Read a reference, with errors that have no source location
static
ParseResult
parseReference(
    char const* const first,
    char const* const last,
    ParsedRef& value)
{
    ParsedRef result;
    ParsedRefSpaces spaces;
    char const* it = parse(first, last, spaces).ptr;
    if (startsWith(it, last, "::"))
    {
        result.IsFullyQualified = true;
        it += 2;
    }
    while (true)
    {
        char const* const start = it;
        ParsedRefComponent component;
        ParseResult read = parse(it, last, component);
        if (!read)
        {
            return read;
        }
        result.Components.push_back(std::move(component));
        it = read.ptr;
        if (!startsWith(afterBlanks(it, last), last, "::"))
        {
            break;
        }
        it = parse(it, last, spaces).ptr + 2;
        // What a `::` follows is part of a nested-name-specifier
        if (result.Components.back().isOperator())
        {
            return failure(
                start,
                "operator '::' is not allowed in nested-name-specifier");
        }
        if (result.Components.back().isConversion())
        {
            return failure(
                start,
                "conversion operator is not allowed in nested-name-specifier");
        }
    }
    char const* const open = afterBlanks(it, last);
    result.HasFunctionParameters = open != last && *open == '(';
    if (result.HasFunctionParameters)
    {
        ParsedRefFunctionSuffix suffix;
        ParseResult read = parse(it, last, suffix, {{}, true});
        if (!read)
        {
            return read;
        }
        result.FunctionParameters = std::move(suffix.Params);
        result.IsVariadic = suffix.IsVariadic;
        result.ExceptionSpec = std::move(suffix.ExceptionSpec);
        result.IsConst = suffix.IsConst;
        result.IsVolatile = suffix.IsVolatile;
        result.Kind = suffix.Kind;
        result.IsExplicitObjectMemberFunction =
            suffix.IsExplicitObjectMemberFunction;
        it = read.ptr;
    }
    value = std::move(result);
    return parsed(it);
}

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRef& value)
{
    ParseResult read = parseReference(first, last, value);
    if (!read)
    {
        // The error of the reference says where it was made
        read.ec = Error(read.ec.reason());
    }
    return read;
}

} // mrdocs::detail
