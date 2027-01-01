//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefTemplateArgument.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefExpression.hpp"
#include "ParsedRefSpaces.hpp"
#include "ParsedRefType.hpp"
#include <mrdocs/Support/String/String.hpp>
#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefTemplateArgument& value,
    ParsedRefTemplateArgument::Options const options)
{
    // https://en.cppreference.com/w/cpp/language/template_parameters#Template_arguments
    // If an argument can be interpreted as both a type-id and an
    // expression, it is always interpreted as a type-id, even if the
    // corresponding template parameter is non-type:

    // In a list, the end of the text is for the list to report
    if (first == last)
    {
        return options.InList
            ? mismatch(first)
            : failure(first, "expected template argument");
    }
    ParsedRefSpaces spaces;
    if (!options.InList)
    {
        std::string const list = std::string(first, last) + '>';
        char const* const begin = list.data();
        char const* const end = begin + list.size();
        ParsedRefTemplateArgument argument;
        ParseResult read = parse(
            begin, end, argument, {options.Context, true});
        char const* it = read ? parse(read.ptr, end, spaces).ptr : read.ptr;
        std::size_t const size = last - first;
        std::size_t const offset = it - begin;
        read.ptr = first + std::min(offset, size);
        if (read && offset > size)
        {
            // The type took the `>` that is not part of the text
            return failure(read.ptr, "expected template argument");
        }
        if (read)
        {
            value = std::move(argument);
        }
        return read;
    }
    char const* const start = parse(first, last, spaces).ptr;
    bool const inParameter = options.Context.InParameter;

    // Where the argument ends when it is an expression. An argument with no
    // end holds a bracket with no partner or nothing closes its list, so the
    // type is only read once the brackets are known to pair up
    ParsedRefExpression expression;
    ParseResult const written =
        parse(start, last, expression, {inParameter});
    if (!written || written.ptr == start)
    {
        // What can only follow an argument stands where one is missing
        bool const isMissing = start == last || *start == ',' ||
            *start == '>' || isCloseBracket(*start);
        return isMissing
            ? failure(start, "expected template argument")
            : failure(written.ptr, "expected '>'");
    }
    char const* const end = written.ptr;

    ParsedRefType type;
    ParseResult read = parse(start, last, type, {true, inParameter});
    // A type-id has no name, so a declarator with one is no type
    if (read && !type.HasName)
    {
        // `N * 2` starts like the type `N*`, and `a >= b` like the type `a`
        // before the end of the list: both are expressions
        char const* const after = afterBlanks(read.ptr, last);
        bool endsHere = after != last && (*after == ',' || *after == '>');
        if (endsHere && startsWith(after, last, ">="))
        {
            endsHere = end <= after;
        }
        if (endsHere)
        {
            Polymorphic<TArg> argument(std::in_place_type<TypeTArg>);
            argument->asType().Type = std::move(*type.Value);
            value.Value = std::move(argument);
            return parsed(read.ptr);
        }
    }

    // If the argument is not a type-id, it is an expression
    Polymorphic<TArg> argument(std::in_place_type<ConstantTArg>);
    static_cast<ConstantTArg&>(*argument).Value.Written =
        trim(std::string_view(start, end - start));
    value.Value = std::move(argument);
    return parsed(end);
}

} // mrdocs::detail
