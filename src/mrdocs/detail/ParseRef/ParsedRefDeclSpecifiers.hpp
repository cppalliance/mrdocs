//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFDECLSPECIFIERS_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFDECLSPECIFIERS_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/Type.hpp>
#include "ParsedRefContext.hpp"

namespace mrdocs::detail {

/*  The declaration specifiers of a type.

    # Example
    Reading `unsigned long const` stores the type `unsigned long`, constant.
*/
struct ParsedRefDeclSpecifiers
{
    /* The type the specifiers name. */
    Optional<Polymorphic<mrdocs::Type>> Type;
};

/*  Read a sequence of declaration specifiers.

    # Example
    @code{.cpp}
    ParsedRefDeclSpecifiers specifiers;
    char const text[] = "long x";
    ParseResult const result = parse(text, text + 6, specifiers);
    std::string const type = toString(**specifiers.Type);
    assert(type == "long");
    assert(result.ptr == text + 5);
    @endcode

    @code{.txt}
    decl-specifier-seq = 1*( spaces decl-specifier spaces )
    @endcode

    After `long`, `short`, `signed` or `unsigned`, a name that is no keyword
    of a type ends the sequence: it is the name of a parameter.

    @param first The next character.
    @param last One past the last character.
    @param value Receives the type, on success.
    @param context Where the specifiers stand.
    @return Success past the specifiers and the white space after them, or a
    failure.

    # Complexity
    Linear in the characters of the specifiers, plus the cost of their
    template arguments.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefDeclSpecifiers& value,
    ParsedRefContext context = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFDECLSPECIFIERS_HPP
