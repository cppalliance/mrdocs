//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFLITERAL_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFLITERAL_HPP

#include <mrdocs/Support/String/Parse.hpp>

namespace mrdocs::detail {

/*  A string or character literal, or the `'` between two digits.

    # Example
    The `'>'` of `box<'>'>`, or the `'` of `1'000`.

    A `,`, a `>` or a `)` in a literal ends nothing. It stores nothing.
*/
struct ParsedRefLiteral
{
    struct Options
    {
        /* The first character of the text, or null when nothing precedes it.

           It tells what precedes a `'`.
        */
        char const* TextBegin = nullptr;
    };
};

/*  Read a literal, or a digit separator.

    A `'` right after a word separates digits, unless the word is `u8`, `u`,
    `U` or `L`, which starts a character literal.

    # Example
    @code{.cpp}
    ParsedRefLiteral literal;
    char const text[] = "'>', int";
    ParseResult const result = parse(text, text + 8, literal);
    assert(result.ptr == text + 3);
    @endcode

    @code{.txt}
    literal   = DQUOTE *( escape / character ) DQUOTE
              / "'" *( escape / character ) "'"
              / "'"          ; after a word that is no literal prefix
    escape    = "\" character
    @endcode

    @param first The next character.
    @param last One past the last character.
    @param value Nothing is stored.
    @param options Where the text starts.
    @return Success past the literal, or a mismatch when no quote comes next
    or nothing closes it.

    # Complexity
    Linear in the characters of the literal, or in those of the rest of the
    text when nothing closes the quote.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefLiteral& value,
    ParsedRefLiteral::Options options = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFLITERAL_HPP
