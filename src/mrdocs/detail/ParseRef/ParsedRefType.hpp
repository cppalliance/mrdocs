//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFTYPE_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFTYPE_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/Type.hpp>
#include "ParsedRefContext.hpp"

namespace mrdocs::detail {

/*  A type: the specifiers and the declarator after them.

    # Example
    Reading `long const* x` stores a pointer to a constant `long`. The name is
    ignored.
*/
struct ParsedRefType
{
    /* The type. */
    Optional<Polymorphic<Type>> Value;

    /* Whether the declarator has a name, which a type-id cannot have. */
    bool HasName = false;
};

/*  Read a type-id, or the type of a parameter with its name.

    @code{.txt}
    type-id = decl-specifier-seq declarator
    @endcode
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefType& value,
    ParsedRefContext context = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFTYPE_HPP
