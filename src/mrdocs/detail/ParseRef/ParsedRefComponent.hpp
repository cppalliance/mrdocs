//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCOMPONENT_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCOMPONENT_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/detail/ParseRef.hpp>

namespace mrdocs::detail {

/*  Read one component of a reference: its name and its template arguments.

    # Example
    Reading `vector<int>::x` stores `vector` and one template argument, and
    `::x` is left.

    @code{.txt}
    component      = spaces unqualified-id [ spaces template-args ]
    unqualified-id = operator-name / conversion-operator
                   / [ "~" spaces ] identifier
    @endcode

    A destructor is named as its class, with a `~`, which stays in the name.

    The `::` between components is not read.

    @param first The next character.
    @param last One past the last character.
    @param value Receives the component, on success. Its names view the text.
    @return Success past the component, or a failure.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefComponent& value);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCOMPONENT_HPP
