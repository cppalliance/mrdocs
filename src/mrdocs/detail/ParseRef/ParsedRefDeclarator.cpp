//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefDeclarator.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefArrayBounds.hpp"
#include "ParsedRefBrackets.hpp"
#include "ParsedRefFunctionSuffix.hpp"
#include "ParsedRefIdentifier.hpp"
#include "ParsedRefParenthesizedDeclarator.hpp"
#include "ParsedRefPointerOperator.hpp"
#include "ParsedRefSpaces.hpp"
#include <mrdocs/Support/Error/Assert.hpp>
#include <utility>

namespace mrdocs::detail {

namespace {

/*  Read the array bounds and function parameters after a declarator, and wrap the type in them.

    # Example
    With `type` holding `long`, reading `[3][6]` leaves in it an array of 3
    arrays of 6 `long`: the last suffix is the closest to `long`, so the
    function calls itself for `[6]` before it makes the array of 3.

    @param first The next character.
    @param last One past the last character.
    @param type The type of the elements or of the result, replaced.
    @param context Where the suffixes stand.
    @return Success past the suffixes, or a failure.
*/
ParseResult
parseSuffixes(
    char const* const first,
    char const* const last,
    Polymorphic<Type>& type,
    ParsedRefContext const context)
{
    char const* const open = afterBlanks(first, last);
    if (open != last && *open == '[')
    {
        // https://en.cppreference.com/w/cpp/language/array
        ParsedRefArrayBounds bounds;
        ParseResult read = parse(open, last, bounds);
        if (!read)
        {
            return read;
        }
        ParseResult rest = parseSuffixes(read.ptr, last, type, context);
        if (!rest)
        {
            return rest;
        }
        if (type->isLValueReference() ||
            type->isRValueReference() ||
            type->isFunction())
        {
            return failure(first, "no array holds references or functions");
        }
        ArrayType array;
        array.Bounds = std::move(bounds.Bounds);
        array.ElementType = std::move(type);
        type = Polymorphic<Type>(std::move(array));
        return rest;
    }
    if (open != last && *open == '(')
    {
        // https://en.cppreference.com/w/cpp/language/function
        ParsedRefFunctionSuffix suffix;
        ParseResult read =
            parse(first, last, suffix, {context, false, true});
        if (!read)
        {
            return read;
        }
        ParseResult rest = parseSuffixes(read.ptr, last, type, context);
        if (!rest)
        {
            return rest;
        }
        if (type->isArray() || type->isFunction())
        {
            return failure(
                first, "no function returns an array or a function");
        }
        FunctionType function;
        function.ReturnType = std::move(type);
        function.ParamTypes = std::move(suffix.Params);
        function.ExceptionSpec = std::move(suffix.ExceptionSpec);
        function.IsVariadic = suffix.IsVariadic;
        function.IsConst = suffix.IsConst;
        function.IsVolatile = suffix.IsVolatile;
        function.RefQualifier = suffix.Kind;
        type = Polymorphic<Type>(std::move(function));
        return rest;
    }
    return parsed(first);
}

} // (anon)

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefDeclarator& value,
    ParsedRefContext const context)
{
    MRDOCS_ASSERT(value.Type);
    Polymorphic<Type>& type = *value.Type;
    // https://en.cppreference.com/w/cpp/language/declarations#Declarators
    ParsedRefSpaces spaces;
    char const* it = parse(first, last, spaces).ptr;
    // Nothing applies to a reference
    while (!type->isLValueReference() && !type->isRValueReference())
    {
        ParsedRefPointerOperator pointer;
        ParseResult read = parse(it, last, pointer);
        if (!read)
        {
            if (read.ec.reason() != mismatchReason)
            {
                return read;
            }
            break;
        }
        applyPointerOperator(std::move(pointer), type);
        it = parse(read.ptr, last, spaces).ptr;
    }
    // A parameter pack: `Args... args`
    // https://en.cppreference.com/w/cpp/language/pack
    bool const isPack = startsWith(it, last, "...");
    if (isPack)
    {
        it = parse(it + 3, last, spaces).ptr;
    }
    char const* inner = nullptr;
    char const* innerEnd = nullptr;
    ParsedRefParenthesizedDeclarator parentheses;
    if (parse(it, last, parentheses, context))
    {
        inner = it + 1;
        ParsedRefBrackets brackets;
        ParseResult const read = parse(it, last, brackets);
        if (!read)
        {
            return failure(it, "expected ')'");
        }
        it = innerEnd = read.ptr;
    }
    else if (it != last && isIdentifierStart(*it))
    {
        // The name of the parameter, which the type leaves out
        if (startsWithTypeKeyword(it, last))
        {
            return failure(it, "expected declarator, not another specifier");
        }
        ParsedRefIdentifier identifier;
        it = parse(it, last, identifier).ptr;
        value.HasName = true;
    }
    ParseResult suffixes = parseSuffixes(it, last, type, context);
    if (!suffixes)
    {
        return suffixes;
    }
    if (inner)
    {
        ParseResult read = parse(inner, last, value, context);
        char const* close =
            parse(read ? read.ptr : inner, last, spaces).ptr;
        bool const closes = read && close != last && *close == ')';
        if (closes)
        {
            ++close;
        }
        if (!closes || close != innerEnd)
        {
            return read
                ? failure(close, "expected ')'")
                : failureOr(std::move(read), close, "expected ')'");
        }
    }
    if (isPack)
    {
        type->IsPackExpansion = true;
    }
    return suffixes;
}

} // mrdocs::detail
