//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefDeclSpecifier.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefBrackets.hpp"
#include "ParsedRefSpaces.hpp"
#include "ParsedRefTypeName.hpp"
#include <mrdocs/Metadata/Name.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <string_view>
#include <utility>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefDeclSpecifier& value,
    ParsedRefDeclSpecifier::Options const options)
{
    // https://en.cppreference.com/w/cpp/language/declarations#Specifiers
    for (std::string_view const word:
         {"const", "volatile", "signed", "unsigned", "short", "long"})
    {
        if (char const* const end = keywordEnd(first, last, word))
        {
            value.Type = std::nullopt;
            return parsed(end);
        }
    }

    // Every other specifier names a type
    if (options.HasType)
    {
        return failure(first, "multiple type declaration specifiers");
    }

    for (std::string_view const word:
         {"char", "char8_t", "char16_t", "char32_t", "wchar_t", "bool", "int",
             "float", "double", "void"})
    {
        if (char const* const end = keywordEnd(first, last, word))
        {
            Polymorphic<Type> type(std::in_place_type<NamedType>);
            NamedType& named = type->asNamed();
            named.Name->Identifier = word;
            if (FundamentalTypeKind kind; fromString(word, kind))
            {
                named.FundamentalType = kind;
            }
            value.Type = std::move(type);
            return parsed(end);
        }
    }

    if (char const* const end = keywordEnd(first, last, "auto"))
    {
        value.Type = Polymorphic<Type>(std::in_place_type<AutoType>);
        return parsed(end);
    }

    ParsedRefSpaces spaces;
    if (char const* const end = keywordEnd(first, last, "decltype"))
    {
        char const* const open = parse(end, last, spaces).ptr;
        if (open != last && *open == '(')
        {
            char const* it = parse(open + 1, last, spaces).ptr;
            if (char const* const word = keywordEnd(it, last, "auto"))
            {
                it = parse(word, last, spaces).ptr;
                if (it != last && *it == ')')
                {
                    Polymorphic<Type> type(std::in_place_type<AutoType>);
                    static_cast<AutoType&>(*type).Keyword =
                        AutoKind::DecltypeAuto;
                    value.Type = std::move(type);
                    return parsed(it + 1);
                }
            }
            if (it == last)
            {
                return failure(it, "expected expression in decltype");
            }
            ParsedRefBrackets brackets;
            ParseResult const read =
                parse(open, last, brackets, {true});
            if (!read)
            {
                return failure(open, "expected expression in decltype");
            }
            std::string_view const expression =
                trim(std::string_view(open + 1, read.ptr - open - 2));
            if (expression.empty())
            {
                return failure(read.ptr, "expected expression in decltype");
            }
            Polymorphic<Type> type(std::in_place_type<DecltypeType>);
            type->asDecltype().Operand.Written = expression;
            value.Type = std::move(type);
            return parsed(read.ptr);
        }
    }

    // A keyword that names no type here is read as a name below, so its
    // failure is kept only for when that fails too
    ParseResult keywordFailure = parsed(first);
    auto const readAfter =
        [&](std::string_view const word, bool const allowTemplateArguments)
            -> char const*
    {
        char const* const end = keywordEnd(first, last, word);
        if (!end)
        {
            return nullptr;
        }
        ParsedRefTypeName name;
        ParseResult read = parse(
            parse(end, last, spaces).ptr,
            last,
            name,
            {allowTemplateArguments, options.Context});
        if (!read)
        {
            keywordFailure = std::move(read);
            return nullptr;
        }
        value.Type = std::move(name.Value);
        return read.ptr;
    };
    for (std::string_view const word: {"class", "struct", "union", "typename"})
    {
        if (char const* const end = readAfter(word, true))
        {
            return parsed(end);
        }
    }
    if (char const* const end = readAfter("enum", false))
    {
        return parsed(end);
    }

    // A previously declared class, enum, typedef or template name
    ParsedRefTypeName name;
    ParseResult read =
        parse(first, last, name, {true, options.Context});
    if (!read)
    {
        return keywordFailure ? read : keywordFailure;
    }
    value.Type = std::move(name.Value);
    return read;
}

} // mrdocs::detail
