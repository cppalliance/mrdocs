//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFANGLEBRACKETS_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFANGLEBRACKETS_HPP

#include <mrdocs/Support/String/Parse.hpp>

namespace mrdocs::detail {

/*  The text from a `<` in an expression to the `>` that closes it.

    # Example
    The `<a < b> >` of `<a < b> >, 1`.

    A `,` or a `>` inside `<...>` ends nothing. It stores nothing.
*/
struct ParsedRefAngleBrackets
{
};

/*  Read from a `<` to its `>`.

    Every `<` counts that is not the start of `<<` or `<=`. Operator tokens,
    literals and bracketed texts count for nothing, and so does a `>=` with a
    space before it. A bracket with no partner fails the rule, and so does a
    closing one that the list did not open.

    # Example
    @code{.cpp}
    ParsedRefAngleBrackets angles;
    char const text[] = "<a < b> >, 1";
    ParseResult const result = parse(text, text + 12, angles);
    assert(result.ptr == text + 9);
    @endcode

    @code{.txt}
    angle-brackets = "<" *content ">"
    content        = angle-brackets / brackets / literal / operator-token
                   / spaced-greater-equal / character
    @endcode

    @param first The `<`.
    @param last One past the last character.
    @param value Nothing is stored.
    @return Success past the `>`, or a mismatch.

    # Complexity
    Linear in the characters it reads.
    A quote that nothing closes is a character, and is read to the end of the
    text each time, so a text that repeats one costs the square of its length.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefAngleBrackets& value);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFANGLEBRACKETS_HPP
