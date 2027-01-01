//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFSPACES_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFSPACES_HPP

#include <mrdocs/Support/String/Parse.hpp>

namespace mrdocs::detail {

/*  The white space that can come between the parts of a reference.

    # Example
    On `  x`, the rule reads the two blanks.

    It stores nothing.
*/
struct ParsedRefSpaces
{};

/*  Read the white space that comes next, which can be none.

    It always succeeds.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefSpaces& value);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFSPACES_HPP
