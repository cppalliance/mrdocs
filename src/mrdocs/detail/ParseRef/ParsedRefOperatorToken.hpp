//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFOPERATORTOKEN_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFOPERATORTOKEN_HPP

#include <mrdocs/Support/String/Parse.hpp>

namespace mrdocs::detail {

/*  An operator of an expression that holds a `<` or a `>`.

    # Example
    The `<<` of `box<x << 2>`, or the `->` of `box<p->x>`.

    These characters neither open nor close a list. It stores nothing.
*/
struct ParsedRefOperatorToken
{
    struct Options
    {
        /* The first character of the text, or null when nothing precedes it.

           It tells whether `operator` precedes a `->`.
        */
        char const* TextBegin = nullptr;
    };
};

/*  Read `<=>`, `<<`, `<=` or `->`.

    `->` is an operator when a name, `~`, `*` or `>` follows it, or a `,` when
    it spells `operator->`. Otherwise its `>` closes a list, as in
    `x<operator->`.

    # Example
    @code{.cpp}
    ParsedRefOperatorToken token;
    char const text[] = "->x";
    ParseResult const result = parse(text, text + 3, token);
    assert(result.ptr == text + 2);
    @endcode

    @code{.txt}
    operator-token = "<=>" / "<<" / "<=" / "->"
    @endcode

    @param first The next character.
    @param last One past the last character.
    @param value Nothing is stored.
    @param options Where the text starts.
    @return Success past the operator, or a mismatch.

    # Complexity
    Linear in the spaces after a `->`.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefOperatorToken& value,
    ParsedRefOperatorToken::Options options = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFOPERATORTOKEN_HPP
