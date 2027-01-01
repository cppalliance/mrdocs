//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefParameter.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefDefaultArgument.hpp"
#include "ParsedRefSpaces.hpp"
#include "ParsedRefType.hpp"
#include <utility>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefParameter& value,
    ParsedRefParameter::Options const options)
{
    if (first == last)
    {
        return mismatch(first);
    }
    ParsedRefParameter result;
    ParsedRefSpaces spaces;
    char const* it = parse(first, last, spaces).ptr;

    // Void parameter: accepted, but doesn't need to be stored
    if (char const* const end = keywordEnd(it, last, "void"))
    {
        char const* const after = parse(end, last, spaces).ptr;
        if (after != last && (*after == ',' || *after == ')'))
        {
            if (options.HasParameters)
            {
                return failure(it, "expected 'void' to be the only parameter");
            }
            if (options.HasVoid)
            {
                return failure(it, "multiple 'void' parameters");
            }
            result.IsVoid = true;
            value = std::move(result);
            return parsed(after);
        }
    }

    // Variadic parameter: accepted, but doesn't need to be stored
    // in the parameter list.
    if (startsWith(it, last, "..."))
    {
        result.IsVariadic = true;
        value = std::move(result);
        return parsed(parse(it + 3, last, spaces).ptr);
    }

    // Empty parameter
    if (it != last && (*it == ',' || *it == ')'))
    {
        return failure(it, "expected parameter type");
    }

    // https://en.cppreference.com/w/cpp/language/function#Parameter_list
    // this? decl-specifier-seq [declarator/abstract-declarator]?
    if (char const* const end = keywordEnd(it, last, "this");
        end && options.IsMember)
    {
        if (options.HasParameters)
        {
            return failure(end, "expected 'this' to be the first parameter");
        }
        result.IsExplicitObject = true;
        it = parse(end, last, spaces).ptr;
    }

    bool const inTemplateArgument = options.Context.InTemplateArgument;
    ParsedRefType type;
    ParseResult read = parse(
        it, last, type, {inTemplateArgument, !inTemplateArgument});
    if (!read)
    {
        return failureOr(std::move(read), first, "expected type-id");
    }
    Polymorphic<Type>& parameter = *type.Value;

    // After determining the type of each parameter, any parameter of type
    // "array of T" or of function type T is adjusted to be "pointer to T".
    // `isDecayedEqual` does it for functions, which the corpus keeps as the
    // declaration writes them.
    // https://en.cppreference.com/w/cpp/language/function#Function_type
    if (parameter->isArray())
    {
        PointerType pointer;
        pointer.PointeeType = std::move(parameter->asArray().ElementType);
        pointer.IsPackExpansion = parameter->IsPackExpansion;
        parameter = Polymorphic<Type>(std::move(pointer));
    }

    // After producing the list of parameter types, any top-level
    // cv-qualifiers modifying a parameter type are deleted when forming the
    // function type.
    parameter->IsConst = false;
    parameter->IsVolatile = false;

    it = parse(read.ptr, last, spaces).ptr;

    // A default argument is read and dropped
    bool const isVoid = parameter->isNamed() &&
        parameter->asNamed().FundamentalType == FundamentalTypeKind::Void;
    if (!inTemplateArgument && it != last && *it == '=')
    {
        if (isVoid)
        {
            return failure(it, "expected default argument");
        }
        ParsedRefDefaultArgument argument;
        ParseResult const argumentRead = parse(it, last, argument);
        if (!argumentRead)
        {
            return failure(argumentRead.ptr, "expected default argument");
        }
        it = argumentRead.ptr;
    }
    result.Type = std::move(type.Value);
    value = std::move(result);
    return parsed(it);
}

} // mrdocs::detail
