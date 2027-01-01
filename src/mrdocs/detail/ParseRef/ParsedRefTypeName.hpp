//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFTYPENAME_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFTYPENAME_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/Type.hpp>
#include "ParsedRefContext.hpp"

namespace mrdocs::detail {

/*  The name of a type, with its `::` scopes and template arguments. */
struct ParsedRefTypeName
{
    struct Options
    {
        /* Whether a `<` after the last name starts its template arguments. */
        bool AllowTemplateArguments = true;

        /* Where the name stands. */
        ParsedRefContext Context = {};
    };

    /* The named type. */
    Optional<Polymorphic<Type>> Value;
};

/*  Read a qualified name.

    @code{.txt}
    type-name = [ "::" ] name *( spaces "::" spaces name )
    name      = identifier [ spaces template-args ]
    @endcode
    The `template` of `a<int>::template b<char>` is not stored. A template
    argument list that fails is left unread, so `a<x)` reads `a`, but `a::`
    fails.

    @param first The next character.
    @param last One past the last character.
    @param value Receives the type, on success.
    @param options What can follow the name, and where it stands.
    @return Success past the name, or a failure.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefTypeName& value,
    ParsedRefTypeName::Options options = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFTYPENAME_HPP
