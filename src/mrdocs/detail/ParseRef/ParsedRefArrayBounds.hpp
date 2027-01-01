//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFARRAYBOUNDS_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFARRAYBOUNDS_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/Metadata/Expression.hpp>
#include <cstdint>

namespace mrdocs::detail {

/*  The bounds of an array, from `[` to `]`.

    # Example
    Reading `[3]` stores the value 3, written `3`. Reading `[n + 1]` stores
    no value, written `n + 1`.

    A number too large for the value leaves it empty, as in
    `[99999999999999999999]`, and the text is kept.
*/
struct ParsedRefArrayBounds
{
    /* The bound as written, and its value when it is a number. */
    ConstantExprInfo<std::uint64_t> Bounds;
};

/*  Read the bounds of an array.

    # Example
    @code{.cpp}
    ParsedRefArrayBounds array;
    char const text[] = "[3]";
    ParseResult const result = parse(text, text + 3, array);
    assert(*array.Bounds.Value == 3);
    assert(result.ptr == text + 3);
    @endcode

    @code{.txt}
    array-bounds = "[" spaces "]"
                 / "[" spaces 1*digit *" " "]"
                 / brackets  ; only "[" and "]" count
    @endcode

    @param first The `[`.
    @param last One past the last character.
    @param value Receives the bounds, on success.
    @return Success past the `]`, or a failure.

    # Complexity
    Linear in the characters between the brackets.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefArrayBounds& value);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFARRAYBOUNDS_HPP
