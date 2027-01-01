//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_DETAIL_PARSEREF_HPP
#define MRDOCS_API_DETAIL_PARSEREF_HPP

#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/Specifiers.hpp>
#include <mrdocs/Metadata/Type.hpp>
#include <mrdocs/Support/String/Parse.hpp>
#include <string_view>
#include <vector>

namespace mrdocs {

struct TArg;

} // mrdocs

namespace mrdocs::detail {

struct ParsedRefComponent {
    // Component name
    std::string_view Name;

    // Whether the component has a template argument list, even an empty
    // one as in `box<>`; if so, this is a specialization
    bool HasTemplateArguments = false;
    std::vector<Polymorphic<TArg>> TemplateArguments;

    // If not None, this is an operator
    // Only the last component can be an operator
    OperatorKind Operator = OperatorKind::None;

    // If not empty, this is a conversion operator
    // Only the last component can be a conversion operator
    Optional<Polymorphic<Type>> ConversionType = std::nullopt;

    constexpr
    bool
    isOperator() const
    {
        return Operator != OperatorKind::None;
    }

    constexpr
    bool
    isConversion() const
    {
        return static_cast<bool>(ConversionType);
    }

    bool
    isSpecialization() const
    {
        return HasTemplateArguments;
    }
};

struct ParsedRef {
    bool IsFullyQualified = false;
    std::vector<ParsedRefComponent> Components;

    // The following are populated when the last element is a function
    bool HasFunctionParameters = false;
    std::vector<Polymorphic<Type>> FunctionParameters;
    bool IsVariadic = false;
    bool IsExplicitObjectMemberFunction = false;
    ReferenceKind Kind = ReferenceKind::None;
    bool IsConst = false;
    bool IsVolatile = false;
    NoexceptInfo ExceptionSpec;
};

/*  Read a reference to a symbol, such as `::a::f(int) const`.

    @code{.txt}
    reference = spaces [ "::" ] component *( spaces "::" component )
                [ function-suffix ]
    @endcode
    Only the last component can be an operator or a conversion operator.

    A default argument with a `<` and no `>` reads on to the `)` of the
    list, so a list that repeats it costs the square of its length.

    @param first The next character.
    @param last One past the last character.
    @param value Receives the reference, on success. Its names view the text.
    @return Success past the reference, which can leave characters, or a
    failure with where the problem is.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRef& value);

} // mrdocs::detail

#endif // MRDOCS_API_DETAIL_PARSEREF_HPP
