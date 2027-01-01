//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFPOINTERANNOTATIONS_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFPOINTERANNOTATIONS_HPP

#include <mrdocs/Support/String/Parse.hpp>

namespace mrdocs::detail {

/*  The words compilers accept on a pointer or reference, such as `__restrict`.

    They change no type, so nothing is stored.
*/
struct ParsedRefPointerAnnotations
{
};

/*  Read the annotations that come next, which can be none.

    @code{.txt}
    pointer-annotations = *( spaces ( "__restrict" / "__restrict__" / "restrict"
                          / "_Nonnull" / "_Nullable" / "_Null_unspecified" ) )
    @endcode

    @param first The next character.
    @param last One past the last character.
    @param value The rule.
    @return Success past the last annotation, or at `first`.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefPointerAnnotations& value);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFPOINTERANNOTATIONS_HPP
