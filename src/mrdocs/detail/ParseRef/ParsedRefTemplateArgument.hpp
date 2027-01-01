//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFTEMPLATEARGUMENT_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFTEMPLATEARGUMENT_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/ADT/Nullable.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/TArg.hpp>
#include "ParsedRefContext.hpp"

namespace mrdocs::detail {

/*  One template argument, a type or an expression.

    It is public to the parser because a tagfile writes a typedef's type and
    a template default as one argument on its own.
*/
struct ParsedRefTemplateArgument
{
    struct Options
    {
        /* Where the list stands. */
        ParsedRefContext Context = {};

        /* Whether the argument is in a list, where a `,` or a `>` follows it.

           Otherwise the text is read as the only argument of a list, so its end
           ends the argument too.
        */
        bool InList = false;
    };

    /* The argument. It holds nothing until the rule succeeds. */
    Polymorphic<TArg> Value =
        nullable_traits<Polymorphic<TArg>>::null();
};

/*  Read one template argument.

    A text that can be a type and an expression is a type, as in C++. A
    type-id names nothing, so `a::value && flag` is an expression.

    @code{.txt}
    template-arg = type-id / expression
    @endcode
    Outside a list, the text is read with the `>` of a list after it, so
    `operator->` is one argument. An expression with no end, as with an
    unmatched bracket, fails with `expected '>'` and no type-id is tried, so
    the failure is at the outermost argument. In a parameter, a `>=` after a
    space reads on to the end of the list, so a list that repeats it costs
    the square of its length.

    @param first The next character.
    @param last One past the last character.
    @param value Receives the argument, on success.
    @param options Where the argument stands.
    @return Success at what follows the argument, or a failure.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefTemplateArgument& value,
    ParsedRefTemplateArgument::Options options = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFTEMPLATEARGUMENT_HPP
