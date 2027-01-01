//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefFunctionSuffix.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefCvQualifiers.hpp"
#include "ParsedRefExceptionSpecification.hpp"
#include "ParsedRefParameter.hpp"
#include "ParsedRefSpaces.hpp"
#include <utility>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefFunctionSuffix& value,
    ParsedRefFunctionSuffix::Options const options)
{
    // https://en.cppreference.com/w/cpp/language/function#Parameter_list
    ParsedRefSpaces spaces;
    char const* it = parse(first, last, spaces).ptr;
    if (it == last || *it != '(')
    {
        return mismatch(first);
    }
    it = parse(it + 1, last, spaces).ptr;
    ParsedRefFunctionSuffix result;
    bool hasVoid = false;
    while (it != last && *it != ')')
    {
        ParsedRefParameter parameter;
        ParseResult read = parse(
            it, last, parameter,
            {options.Context, options.IsMember, !result.Params.empty(),
                hasVoid});
        if (!read)
        {
            return failureOr(
                std::move(read), it, "expected function parameter");
        }
        if (parameter.IsVariadic)
        {
            result.IsVariadic = true;
        }
        else if (parameter.IsVoid)
        {
            hasVoid = true;
        }
        else
        {
            result.Params.push_back(std::move(*parameter.Type));
            result.IsExplicitObjectMemberFunction =
                result.IsExplicitObjectMemberFunction ||
                parameter.IsExplicitObject;
        }
        it = parse(read.ptr, last, spaces).ptr;
        if (it == last || *it != ',')
        {
            break;
        }
        it = parse(it + 1, last, spaces).ptr;
    }
    it = parse(it, last, spaces).ptr;
    if (it == last || *it != ')')
    {
        return failure(it, "expected ')'");
    }
    ++it;

    // cv and ref qualifiers, of a non-static member function or of a function
    // type
    if (options.InDeclarator ||
        (options.IsMember && !result.IsExplicitObjectMemberFunction))
    {
        ParsedRefCvQualifiers qualifiers;
        ParseResult read = parse(it, last, qualifiers);
        if (!read)
        {
            return read;
        }
        result.IsConst = qualifiers.IsConst;
        result.IsVolatile = qualifiers.IsVolatile;
        it = read.ptr;
        if (it != last && *it == '&')
        {
            result.Kind = ReferenceKind::LValue;
            it = parse(it + 1, last, spaces).ptr;
            if (it != last && *it == '&')
            {
                result.Kind = ReferenceKind::RValue;
                it = parse(it + 1, last, spaces).ptr;
            }
        }
    }

    ParsedRefExceptionSpecification exception;
    ParseResult read = parse(it, last, exception);
    if (!read)
    {
        return read;
    }
    result.ExceptionSpec = std::move(exception.Value);
    value = std::move(result);
    return read;
}

} // mrdocs::detail
