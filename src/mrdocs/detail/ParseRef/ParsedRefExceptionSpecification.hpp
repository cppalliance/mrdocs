//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFEXCEPTIONSPECIFICATION_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFEXCEPTIONSPECIFICATION_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/Metadata/Specifiers.hpp>

namespace mrdocs::detail {

/*  The `noexcept` or `throw` of a function.

    # Example
    Reading `noexcept(N > 0)` stores the operand `N > 0`.
*/
struct ParsedRefExceptionSpecification
{
    /* The specification. */
    NoexceptInfo Value;
};

/*  Read an exception specification, which can be absent.

    `throw()` is the same as `noexcept(true)`. `throw(std::bad_alloc)` is read
    and dropped, as no part of a reference holds the types.

    # Example
    @code{.cpp}
    ParsedRefExceptionSpecification specification;
    char const text[] = "noexcept(N > 0)";
    ParseResult const result = parse(text, text + 15, specification);
    assert(specification.Value.Operand == "N > 0");
    assert(result.ptr == text + 15);
    @endcode

    @code{.txt}
    exception-spec = [ "noexcept" spaces [ brackets ]
                   / "throw" spaces brackets ]
                     ; the brackets start with "("
    @endcode

    @param first The next character.
    @param last One past the last character.
    @param value Receives the specification, on success.
    @return Success past what was read, or a failure for a `throw` with no
    parentheses.

    # Complexity
    Linear in the characters of the specification.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefExceptionSpecification& value);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFEXCEPTIONSPECIFICATION_HPP
