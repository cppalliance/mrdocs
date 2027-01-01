//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFBRACKETS_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFBRACKETS_HPP

#include <mrdocs/Support/String/Parse.hpp>

namespace mrdocs::detail {

/*  The text from a `(`, `[` or `{` to the bracket that closes it.

    # Example
    The `(a, ")")` of `(a, ")") > b`.

    A `,` or a `>` inside brackets ends nothing. It stores nothing.
*/
struct ParsedRefBrackets
{
    struct Options
    {
        /* Whether only the kind of bracket that comes first counts.

           The other brackets and the literals are then any characters, as in
           the operand of `decltype` and in an array bound.
        */
        bool SameKindOnly = false;
    };
};

/*  Read a balanced bracketed text.

    # Example
    @code{.cpp}
    ParsedRefBrackets brackets;
    char const text[] = "(a(b))c";
    ParseResult const result = parse(text, text + 7, brackets);
    assert(result.ptr == text + 6);
    @endcode

    @code{.txt}
    brackets = "(" *content ")" / "[" *content "]" / "{" *content "}"
    content  = brackets / literal / character  ; no unpaired bracket
    @endcode

    A rule that walks a text and meets an opener where this rule fails, fails
    too, so no bracket is read twice by one walk.

    @param first The opening bracket.
    @param last One past the last character.
    @param value Nothing is stored.
    @param options Which brackets count.
    @return Success past the closing bracket, or a mismatch.

    # Complexity
    Linear in the characters it reads.
    A quote that nothing closes is a character, and is read to the end of the
    text each time, so a text that repeats one costs the square of its length.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefBrackets& value,
    ParsedRefBrackets::Options options = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFBRACKETS_HPP
