//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCONVERSIONOPERATOR_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCONVERSIONOPERATOR_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/Type.hpp>

namespace mrdocs::detail {

/*  A conversion operator, `operator` followed by a type.

    # Example
    Reading `operator unsigned long()` stores the type `unsigned long`, and
    `()` is left.
*/
struct ParsedRefConversionOperator
{
    /* The type converted to. */
    Optional<Polymorphic<mrdocs::Type>> Type;
};

/*  Read a conversion operator.

    The type is read with the specifiers and the pointer operators of a
    parameter type. It has no array or function declarator, so parentheses
    after it are the parameters of the operator.

    # Example
    @code{.cpp}
    ParsedRefConversionOperator conversion;
    char const text[] = "operator int const&()";
    ParseResult const result = parse(text, text + 21, conversion);
    std::string const type = toString(**conversion.Type);
    assert(type == "const int&");
    assert(result.ptr == text + 19);
    @endcode

    @code{.txt}
    conversion-operator = "operator" spaces decl-specifier-seq
                          *( spaces ptr-operator )
    @endcode

    @param first The next character.
    @param last One past the last character.
    @param value Receives the type, on success.
    @return Success past the type, or a failure.

    # Complexity
    Linear in the characters of the operator, plus the cost of the template
    arguments of its type.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefConversionOperator& value);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCONVERSIONOPERATOR_HPP
