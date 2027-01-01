//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCLOSINGANGLE_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCLOSINGANGLE_HPP

#include <mrdocs/Support/String/Parse.hpp>

namespace mrdocs::detail {

/*  The rest of a template argument list after a `>=`, up to a `>` that closes it.

    # Example
    In `f(x<N >= 4> a)`, the text `>= 4>`.

    It tells whether the `>=` is an operator of an argument or the end of the
    list. It stores nothing.
*/
struct ParsedRefClosingAngle
{
};

/*  Find a `>` after this `>=` that closes the list the `>=` is in.

    The `>` has to come before an unmatched `)`, `]` or `}`, and before a
    bracket or a `<` with no partner. One that comes
    after a `,` counts only when no `=` is between the two, as that `=` starts
    a default argument, where `>` is an operator.

    # Example
    - `>= 4> a)`: success.
    - `>= 4, int> a)`: success.
    - `>= 2, M == 3> a)`: success.
    - `>=0, int b)`: mismatch.
    - `>=0, int b = x > y)`: mismatch.

    In a parameter `int >=0` is a list and a default argument, while `n >= 4>`
    is an argument of the list. A default that holds a `>` outside brackets,
    as in `>=1 > 0, int b)`, is taken for the rest of the list, since only a
    compiler can tell the two apart.

    @code{.txt}
    closing-angle = ">=" *content ">"
    content       = angle-brackets / brackets / literal / operator-token
                  / spaced-greater-equal / "==" / "!=" / character
    @endcode

    @param first The `>=`.
    @param last One past the last character.
    @param value Nothing is stored.
    @return Success past the `>`, or a mismatch.

    # Complexity
    Linear in the characters up to the `>` or the end of the list of
    parameters.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefClosingAngle& value);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCLOSINGANGLE_HPP
