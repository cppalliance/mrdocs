//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFPOINTEROPERATOR_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFPOINTEROPERATOR_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/Type.hpp>

namespace mrdocs::detail {

/*  One `*`, `C::*`, `&` or `&&`, with the qualifiers of a pointer.

    # Example
    The `* const` of `long* const x`, or the `C::*` of `long C::* x`.
*/
struct ParsedRefPointerOperator
{
    /* What the operator declares. */
    enum class Kind
    {
        Pointer,
        LValueReference,
        RValueReference,
        MemberPointer
    };

    /* What the operator declares. */
    Kind Operator = Kind::Pointer;

    /* Whether the pointer is `const`. */
    bool IsConst = false;

    /* Whether the pointer is `volatile`. */
    bool IsVolatile = false;

    /* The class of a pointer to member. */
    Optional<Polymorphic<Type>> ParentType;
};

/*  Read one pointer or reference operator.

    # Example
    @code{.cpp}
    ParsedRefPointerOperator pointer;
    char const text[] = "* const x";
    ParseResult const result = parse(text, text + 9, pointer);
    assert(pointer.IsConst);
    assert(result.ptr == text + 8);
    @endcode

    @code{.txt}
    ptr-operator = ( "&&" / "&" ) pointer-annotations
                 / [ nested-name-specifier spaces ] "*" pointer-annotations
                   cv-qualifiers pointer-annotations
    @endcode

    @param first The next character.
    @param last One past the last character.
    @param value Receives the operator, on success.
    @return Success past the operator, a mismatch when none comes next, or a
    failure when a qualifier is repeated.

    # Complexity
    Linear in the characters of the operator.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefPointerOperator& value);

/*  Replace a type with the pointer or reference to it.

    Nothing applies to a reference, which the caller checks.

    @param pointer The operator, whose class of a pointer to member is moved
    from.
    @param type The type the operator applies to, replaced.
*/
void
applyPointerOperator(
    ParsedRefPointerOperator&& pointer,
    Polymorphic<Type>& type);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFPOINTEROPERATOR_HPP
