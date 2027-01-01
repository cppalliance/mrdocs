//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCVQUALIFIERS_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCVQUALIFIERS_HPP

#include <mrdocs/Support/String/Parse.hpp>

namespace mrdocs::detail {

/*  The `const` and `volatile` of a pointer or of a member function.

    # Example
    Reading `const volatile x` sets both flags, and `x` is left.
*/
struct ParsedRefCvQualifiers
{
    /* Whether `const` is written. */
    bool IsConst = false;

    /* Whether `volatile` is written. */
    bool IsVolatile = false;
};

/*  Read the qualifiers that come next, which can be none.

    # Example
    @code{.cpp}
    ParsedRefCvQualifiers qualifiers;
    char const text[] = "const x";
    ParseResult const result = parse(text, text + 7, qualifiers);
    assert(qualifiers.IsConst);
    assert(result.ptr == text + 6);
    @endcode

    @code{.txt}
    cv-qualifiers = *( spaces ( "const" / "volatile" ) ) spaces
                                           ; each at most once
    @endcode

    @param first The next character.
    @param last One past the last character.
    @param value Receives the flags, on success.
    @return Success past the qualifiers and the white space after them, or a
    failure when one is repeated.

    # Complexity
    Linear in the characters of the qualifiers and the spaces.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefCvQualifiers& value);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCVQUALIFIERS_HPP
