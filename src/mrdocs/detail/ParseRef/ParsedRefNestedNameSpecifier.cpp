//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefNestedNameSpecifier.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefAngleBrackets.hpp"
#include "ParsedRefIdentifier.hpp"
#include "ParsedRefSpaces.hpp"
#include "ParsedRefTemplateArgumentList.hpp"
#include <utility>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefNestedNameSpecifier& value,
    ParsedRefNestedNameSpecifier::Options const options)
{
    char const* it = startsWith(first, last, "::") ? first + 2 : first;
    Optional<Polymorphic<Name>> parent;
    ParsedRefSpaces spaces;
    while (true)
    {
        // Most texts tried here start with no identifier, and finding that
        // out from one character costs less than the error of the rule
        char const* const start = parse(it, last, spaces).ptr;
        if (start == last || !isIdentifierStart(*start))
        {
            // What follows the last `::` is the white space before it
            if (!parent)
            {
                return mismatch(first);
            }
            value.Scope = std::move(parent);
            return parsed(start);
        }
        ParsedRefIdentifier identifier;
        ParseResult const read = parse(start, last, identifier, {true});
        if (!read)
        {
            return mismatch(first);
        }
        it = parse(read.ptr, last, spaces).ptr;
        Polymorphic<Name> name(std::in_place_type<IdentifierName>);
        if (it != last && *it == '<')
        {
            ParsedRefAngleBrackets angles;
            ParseResult const skipped = parse(it, last, angles);
            if (!skipped ||
                !startsWith(parse(skipped.ptr, last, spaces).ptr, last, "::"))
            {
                return mismatch(first);
            }
            if (!options.ReadTemplateArguments)
            {
                it = parse(skipped.ptr, last, spaces).ptr;
            }
            else
            {
                ParsedRefTemplateArgumentList list;
                ParseResult const listRead = parse(it, last, list);
                if (!listRead)
                {
                    return mismatch(first);
                }
                SpecializationName specialization;
                specialization.TemplateArgs = std::move(list.Arguments);
                name = Polymorphic<Name>(
                    std::in_place_type<SpecializationName>,
                    std::move(specialization));
                it = parse(listRead.ptr, last, spaces).ptr;
            }
        }
        name->Identifier = identifier.Name;
        name->Prefix = std::move(parent);
        parent = std::move(name);
        if (!startsWith(it, last, "::"))
        {
            return mismatch(first);
        }
        it = parse(it + 2, last, spaces).ptr;
    }
}

} // mrdocs::detail
