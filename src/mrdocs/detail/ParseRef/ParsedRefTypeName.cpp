//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefTypeName.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefIdentifier.hpp"
#include "ParsedRefSpaces.hpp"
#include "ParsedRefTemplateArgumentList.hpp"
#include <mrdocs/Metadata/Name.hpp>
#include <utility>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefTypeName& value,
    ParsedRefTypeName::Options const options)
{
    Optional<Polymorphic<Name>> parent;
    ParsedRefSpaces spaces;
    char const* it = startsWith(first, last, "::") ? first + 2 : first;
    it = parse(it, last, spaces).ptr;
    while (true)
    {
        ParsedRefIdentifier identifier;
        ParseResult const read = parse(it, last, identifier, {true});
        if (!read)
        {
            // There is a name at the start, and after every `::`
            return read;
        }
        it = read.ptr;

        Polymorphic<Name> name(std::in_place_type<IdentifierName>);
        char const* const open = parse(it, last, spaces).ptr;
        if (open != last && *open == '<')
        {
            // A list that fails is left unread, and the name is all there is
            ParsedRefTemplateArgumentList list;
            if (ParseResult const listRead =
                    parse(open, last, list, options.Context))
            {
                // The arguments of a name before a `::` are read even when
                // the last name takes none
                char const* const next =
                    parse(listRead.ptr, last, spaces).ptr;
                if (options.AllowTemplateArguments ||
                    startsWith(next, last, "::"))
                {
                    SpecializationName specialization;
                    specialization.TemplateArgs = std::move(list.Arguments);
                    name = Polymorphic<Name>(
                        std::in_place_type<SpecializationName>,
                        std::move(specialization));
                    it = listRead.ptr;
                }
            }
        }
        name->Identifier = identifier.Name;
        // The prefix is moved, as copying it at each `::` costs the square of
        // the length of the name
        name->Prefix = std::move(parent);
        parent = std::move(name);

        char const* const separator = parse(it, last, spaces).ptr;
        if (!startsWith(separator, last, "::"))
        {
            break;
        }
        it = parse(separator + 2, last, spaces).ptr;
    }
    Polymorphic<Type> type(std::in_place_type<NamedType>);
    type->asNamed().Name = std::move(*parent);
    value.Value = std::move(type);
    return parsed(it);
}

} // mrdocs::detail
