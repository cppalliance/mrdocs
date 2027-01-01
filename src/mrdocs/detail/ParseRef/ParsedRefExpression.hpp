//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFEXPRESSION_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFEXPRESSION_HPP

#include <mrdocs/Support/String/Parse.hpp>

namespace mrdocs::detail {

/*  An expression used as a template argument.

    # Example
    The `N * 2` of `box<N * 2, int>`.

    The characters that end an argument can be part of an expression. It stores
    nothing: the argument keeps the text as written.
*/
struct ParsedRefExpression
{
    struct Options
    {
        /* Whether the list is in a parameter, as in `ParsedRefContext`. */
        bool InParameter = false;
    };
};

/*  Read an expression up to the `,` or `>` that ends it.

    The end is outside every `<...>`, every pair of brackets and every
    literal, and comes before an unmatched `)`, `]` or `}`. An opening bracket
    or a `<` with no partner fails the rule. `ParsedRefOperatorToken` says
    which characters
    are operators. A `>=` with a space before it is one too, except in a
    parameter where `ParsedRefClosingAngle` finds nothing else to close the
    list.

    # Example
    - `(a > b)>`: up to the last `>`.
    - `a >= b>`: up to the last `>`.
    - `x << 2, int>`: up to the `,`.
    - `','>`: up to the `>`.
    - `a`: a mismatch, as nothing ends it.

    @code{.txt}
    expression = *content                      ; then "," or ">"
    content    = angle-brackets / brackets / literal / operator-token
               / spaced-greater-equal / character
    @endcode

    @param first The first character of the expression.
    @param last One past the last character.
    @param value Nothing is stored.
    @param options Where the expression stands.
    @return Success at the `,` or `>`, or a mismatch.

    # Complexity
    Linear in the characters of the expression, or in those read before it
    fails. In a parameter, a spaced `>=` adds one `ParsedRefClosingAngle`.
    A quote that nothing closes is a character, and is read to the end of the
    text each time, so a text that repeats one costs the square of its length.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefExpression& value,
    ParsedRefExpression::Options options = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFEXPRESSION_HPP
