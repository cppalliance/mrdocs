//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFOPERATOR_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFOPERATOR_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/Metadata/Specifiers.hpp>
#include <string_view>

namespace mrdocs::detail {

/*  An operator name, from `operator` to the last character of its symbol.

    # Example
    Reading `operator<<(int)` stores the operator `<<`, and `(int)` is left.

    Some symbols, such as `()` and `<`, also separate the parts of a reference.
*/
struct ParsedRefOperator
{
    /* Which operator it is. */
    OperatorKind Operator = OperatorKind::None;

    /* The name of the operator, such as `operator<<`. */
    std::string_view Name;
};

/*  Read an operator name.

    # Example
    @code{.cpp}
    ParsedRefOperator name;
    char const text[] = "operator<<(int)";
    ParseResult const result = parse(text, text + 15, name);
    assert(name.Name == "operator<<");
    assert(result.ptr == text + 10);
    @endcode

    @code{.txt}
    operator-name = "operator" spaces ( "()" / "<=>" / "<<=" / "<<" / "<="
                  / "<" / symbol )
    symbol        = 1*( character except "<" "(" "." ":" " " )
                                        ; that spells an operator
    @endcode

    @param first The next character.
    @param last One past the last character.
    @param value Receives the operator, on success.
    @return Success past the symbol, or a failure. A conversion operator is a
    failure.

    # Complexity
    Linear in the characters of the operator.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefOperator& value);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFOPERATOR_HPP
