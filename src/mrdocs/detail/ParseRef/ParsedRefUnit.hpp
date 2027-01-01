//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFUNIT_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFUNIT_HPP

#include <mrdocs/Support/String/Parse.hpp>

namespace mrdocs::detail {

/*  A part of a text whose content ends nothing.

    # Example
    The `->` of `p->x>`, the `','` of `','>`, or the `(a > b)` of `(a > b)>`.

    It stores nothing.
*/
struct ParsedRefUnit
{
    struct Options
    {
        /* The first character of the text, or null when nothing precedes it.

           It tells what precedes a `'` and a `->`.
        */
        char const* TextBegin = nullptr;
    };
};

/*  Read an operator token, a literal or a bracketed text.

    @code{.txt}
    unit = operator-token / literal / brackets
    @endcode

    @return Success past the part, or a mismatch: none starts here, or an
    opening bracket has no partner.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefUnit& value,
    ParsedRefUnit::Options options = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFUNIT_HPP
