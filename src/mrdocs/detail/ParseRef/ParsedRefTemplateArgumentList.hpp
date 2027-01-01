//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFTEMPLATEARGUMENTLIST_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFTEMPLATEARGUMENTLIST_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/TArg.hpp>
#include <vector>
#include "ParsedRefContext.hpp"

namespace mrdocs::detail {

/*  A template argument list, from `<` to `>`. */
struct ParsedRefTemplateArgumentList
{
    /* The arguments. */
    std::vector<Polymorphic<TArg>> Arguments;
};

/*  Read a template argument list.

    @code{.txt}
    template-args = "<" [ template-arg *( "," template-arg ) ] ">"
    @endcode
    In a template argument, `<=` and `<<` are operators and start no list.

    @param first The `<`.
    @param last One past the last character.
    @param value Receives the arguments, on success.
    @param context Where the list stands.
    @return Success past the `>`, or a failure.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefTemplateArgumentList& value,
    ParsedRefContext context = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFTEMPLATEARGUMENTLIST_HPP
