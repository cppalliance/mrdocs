//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefDeclSpecifiers.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefDeclSpecifier.hpp"
#include "ParsedRefSpaces.hpp"
#include <mrdocs/Metadata/Name.hpp>
#include <mrdocs/Support/Container/Algorithm.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <llvm/ADT/SmallVector.h>
#include <format>
#include <string_view>
#include <utility>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefDeclSpecifiers& value,
    ParsedRefContext const context)
{
    static constexpr std::string_view typeModifiers[] = {
        "long", "short", "signed", "unsigned"
    };
    static constexpr std::string_view typeSpecifiers[] = {
        "long", "short", "signed", "unsigned", "const", "volatile"
    };

    // https://en.cppreference.com/w/cpp/language/declarations#Specifiers
    // decl-specifier-seq is a sequence whitespace-separated decl-specifier's
    Optional<Polymorphic<Type>> dest;
    llvm::SmallVector<std::string_view, 8> specifiers;
    ParsedRefSpaces spaces;
    char const* it = first;
    while (true)
    {
        it = parse(it, last, spaces).ptr;
        if (it != last && (*it == ',' || *it == ')' || *it == '&'))
        {
            break;
        }
        // In `long x`, the type is `long` and `x` is the declarator
        if (!dest && containsAny(specifiers, typeModifiers) &&
            it != last && isIdentifierStart(*it) &&
            !startsWithTypeKeyword(it, last))
        {
            break;
        }
        ParsedRefDeclSpecifier specifier;
        ParseResult read = parse(
            it, last, specifier, {static_cast<bool>(dest), context});
        if (!read)
        {
            // This is the end of the specifiers, followed by a declarator, or
            // an error. It is an error when nothing named a type and there is
            // no "long", "short", "signed" or "unsigned" to infer one from
            if (!dest && !containsAny(specifiers, typeModifiers))
            {
                return failureOr(
                    std::move(read), it, "expected declaration specifier");
            }
            break;
        }
        if (specifier.Type)
        {
            dest = std::move(specifier.Type);
        }
        auto const written = trim(std::string_view(it, read.ptr - it));
        if (contains(typeSpecifiers, written))
        {
            specifiers.push_back(written);
        }
        it = read.ptr;
        if (it == last || !isSpace(*it))
        {
            break;
        }
    }
    if (!dest && specifiers.empty())
    {
        // We need at least one type declarator or specifier
        return mismatch(first);
    }

    // Look for conflicting specifiers
    if (specifiers.size() > 1)
    {
        // - "const" and "volatile" can be combined with any type specifier
        //    except itself
        if (containsN(specifiers, "const", 2))
        {
            return failure(first, "multiple 'const' specifiers");
        }
        if (containsN(specifiers, "volatile", 2))
        {
            return failure(first, "multiple 'volatile' specifiers");
        }
        // - "signed" or "unsigned" can be combined with "char", "long",
        //   "short", or "int".
        if (containsNAny(specifiers, {"signed", "unsigned"}, 2))
        {
            return failure(
                first, "multiple 'signed' or 'unsigned' specifiers");
        }
        // - "short" or "long" can be combined with int.
        // - "long" can be combined with "double" and "long"
        // "short" is allowed only once
        // "long" is allowed twice
        if (containsN(specifiers, "short", 2))
        {
            return failure(first, "too many 'short' specifiers");
        }
        if (contains(specifiers, "short") && contains(specifiers, "long"))
        {
            return failure(first, "cannot combine 'short' with 'long'");
        }
        if (containsN(specifiers, "long", 3))
        {
            return failure(first, "too many 'long' specifiers");
        }
    }

    // "signed", "unsigned", "short" and "long" mean "int" on their own
    auto const inferInt = [&dest]
    {
        if (!dest)
        {
            dest = Polymorphic<Type>(std::in_place_type<NamedType>);
            NamedType& named = (*dest)->asNamed();
            named.Name->Identifier = "int";
            named.FundamentalType = FundamentalTypeKind::Int;
        }
    };

    if (containsAny(specifiers, {"signed", "unsigned"}))
    {
        bool const explicitlySigned = contains(specifiers, "signed");
        std::string_view const sign = explicitlySigned ? "signed" : "unsigned";
        inferInt();
        if (!(*dest)->isNamed())
        {
            return failure(it, std::format(
                "expected named type for '{}' specifier", sign));
        }
        NamedType& named = (*dest)->asNamed();
        if (!named.FundamentalType)
        {
            return failure(it, std::format(
                "expected fundamental type for '{}' specifier", sign));
        }
        bool const promoted =
            explicitlySigned ?
                makeSigned(*named.FundamentalType) :
                makeUnsigned(*named.FundamentalType);
        if (!promoted)
        {
            return failure(it, std::format(
                "expected 'int' or 'char' for '{}' specifier", sign));
        }
        // Add the specifier to the type name
        named.Name->Identifier = toString(*named.FundamentalType);
    }

    // - "short" can be combined with int.
    if (contains(specifiers, "short"))
    {
        inferInt();
        if (!(*dest)->isNamed())
        {
            return failure(first, "expected named type for 'short' specifier");
        }
        NamedType& named = (*dest)->asNamed();
        if (!named.FundamentalType)
        {
            return failure(
                first, "expected fundamental type for 'short' specifier");
        }
        if (!makeShort(*named.FundamentalType))
        {
            return failure(first, "expected 'int' for 'short' specifier");
        }
        named.Name->Identifier = toString(*named.FundamentalType);
    }

    // - "long" can be combined with "int", "double" and "long"
    if (contains(specifiers, "long"))
    {
        inferInt();
        if (!(*dest)->isNamed())
        {
            return failure(first, "expected named type for 'long' specifier");
        }
        NamedType& named = (*dest)->asNamed();
        if (!named.FundamentalType)
        {
            return failure(
                first, "expected fundamental type for 'long' specifier");
        }
        if (!makeLong(*named.FundamentalType))
        {
            return failure(
                first, "expected 'int' or 'double' for 'long' specifier");
        }
        if (containsN(specifiers, "long", 2) &&
            !makeLong(*named.FundamentalType))
        {
            return failure(
                first,
                "expected 'int' or 'double' for 'long long' specifier");
        }
        named.Name->Identifier = toString(*named.FundamentalType);
    }

    if (!dest)
    {
        return failure(first, "expected parameter type");
    }

    (*dest)->IsConst = contains(specifiers, "const");
    (*dest)->IsVolatile = contains(specifiers, "volatile");
    value.Type = std::move(dest);
    return parsed(it);
}

} // mrdocs::detail
