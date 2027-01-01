//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFPARENTHESIZEDDECLARATOR_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFPARENTHESIZEDDECLARATOR_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include "ParsedRefContext.hpp"

namespace mrdocs::detail {

/*  The start of parentheses that hold a declarator, and not function parameters.

    # Example
    The `(*x)` of `long (*x)[3]`, and not the `(int)` of `long (int)`.

    Both can follow a type, and they are applied in a different order. It
    stores nothing.
*/
struct ParsedRefParenthesizedDeclarator
{};

/*  Tell whether the parentheses that come next hold a declarator.

    # Example
    After the specifier `long`:

    - `(*x)[3]`: success, a type never starts with `*`.
    - `(x)` and `(x(int))`: success, `x` is a name.
    - `(C::*x)`: success, `C::*` is a pointer to member.
    - `(...x)`: success, `x` is the name of a pack.
    - `(int)`: mismatch, `int` is the type of a parameter.
    - `(A, int)` and `(A& a)`: mismatch, `A` is a type.
    - `()` and `(...)`: mismatch, no declarator is there.

    `(A)` could be both. It is a declarator, as a parameter is written with a
    name more often. In a template argument, `F<long(A)>` or `F<long(int(A))>`,
    it is not: names are rare there.

    @code{.txt}
    parenthesized = "(" spaces ( "..." spaces identifier / "*" / "&" / "("
                  / "[" / name ( ")" / "(" / "[" )
                  / nested-name-specifier "*" )
    @endcode

    @param first The `(`.
    @param last One past the last character.
    @param value Nothing is stored.
    @param context Where the parentheses stand.
    @return Success, or a mismatch. The caller only looks at which.

    # Complexity
    Linear in the length of the first name in the parentheses.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefParenthesizedDeclarator& value,
    ParsedRefContext context = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFPARENTHESIZEDDECLARATOR_HPP
