//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFDEFAULTARGUMENT_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFDEFAULTARGUMENT_HPP

#include <mrdocs/Support/String/Parse.hpp>

namespace mrdocs::detail {

/*  The default argument of a parameter, from its `=`.

    # Example
    The `= 0` of `f(int x = 0)`.

    A `<` right after a name can open a template argument list or compare two
    values, and C++ tells the two apart by looking the name up, which a
    reference cannot. So the angle brackets decide:

    - `std::pair<int, int>()`: the `<` has its `>`, so it opens a list, and
      the `,` inside ends nothing.
    - `i<n`: the `<` has no `>`, so it is an operator.

    The first `<` with no `>` also makes every later `<` of the same default
    argument a character, so that the rule reads the text once. A list after
    such a comparison is then not seen: in `i<n && x<int, int>::v` the
    argument ends at the `,` inside `x<int, int>`, and the reference that
    holds it is rejected.

    A reference can be written as the declaration is, and a default argument is
    no part of the signature. It stores nothing.
*/
struct ParsedRefDefaultArgument
{};

/*  Read a default argument, up to the `,` or `)` after it.

    The end is the first `,` or `)` outside any bracket, template argument
    list and literal. An opening bracket with no partner fails the rule. A `<`
    can open a list only when it follows a name with no space in between, and
    `ParsedRefDefaultArgument` says when it does.

    # Example
    - `= 0)`: up to the `)`.
    - `= std::pair<int, int>(), int b)`: up to `, int b)`.
    - `= ',')`: up to the last `)`.
    - `= )`: a mismatch, there is no argument.
    - `== 0)`: a mismatch, `==` starts no default argument.

    @code{.txt}
    default-argument = "=" 1*content           ; then "," or ")"
    content          = angle-brackets / brackets / literal / character
    @endcode

    @param first The `=`.
    @param last One past the last character.
    @param value Nothing is stored.
    @return Success at the `,` or `)`, or a mismatch where the argument stops
    being one.

    # Complexity
    Linear in the characters of the argument, plus those one `<` with no `>`
    reads ahead, at most to the end of the text.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefDefaultArgument& value);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFDEFAULTARGUMENT_HPP
