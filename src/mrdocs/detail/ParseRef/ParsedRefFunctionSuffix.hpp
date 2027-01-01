//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFFUNCTIONSUFFIX_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFFUNCTIONSUFFIX_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/Specifiers.hpp>
#include <mrdocs/Metadata/Type.hpp>
#include <vector>
#include "ParsedRefContext.hpp"

namespace mrdocs::detail {

/*  A parameter list and the qualifiers after it.

    # Example
    Reading `(int, ...) noexcept` stores one parameter, `IsVariadic`, and the
    specification.
*/
struct ParsedRefFunctionSuffix
{
    struct Options
    {
        /* Where the list stands. */
        ParsedRefContext Context = {};

        /* Whether this is the function a reference names.

           That one can be a member, so `this`, `const`, `volatile`, `&` and
           `&&` are read.
        */
        bool IsMember = false;

        /* Whether the list is in a declarator, whose function type can have
           `const`, `volatile`, `&` and `&&`, as in `void (s::*)() const`.
        */
        bool InDeclarator = false;
    };

    /* The types of the parameters. */
    std::vector<Polymorphic<Type>> Params;

    /* Whether the list has `...`. */
    bool IsVariadic = false;

    /* The `noexcept` or `throw` after the list. */
    NoexceptInfo ExceptionSpec;

    /* Whether `const` follows the parameters of a member function. */
    bool IsConst = false;

    /* Whether `volatile` follows the parameters of a member function. */
    bool IsVolatile = false;

    /* The `&` or `&&` after the parameters of a member function. */
    ReferenceKind Kind = ReferenceKind::None;

    /* Whether the first parameter of a member function is written with `this`. */
    bool IsExplicitObjectMemberFunction = false;
};

/*  Read a parameter list and what follows it.

    # Example
    @code{.cpp}
    ParsedRefFunctionSuffix suffix;
    char const text[] = "(int, ...) const";
    ParseResult const result = parse(text, text + 16, suffix, {{}, true});
    std::size_t const parameters = suffix.Params.size();
    assert(parameters == 1);
    assert(suffix.IsVariadic);
    assert(suffix.IsConst);
    assert(result.ptr == text + 16);
    @endcode

    @code{.txt}
    function-suffix = spaces "(" spaces [ parameter *( "," spaces parameter )
                      [ "," spaces ] ] ")" [ cv-qualifiers spaces
                      [ "&" spaces [ "&" spaces ] ] ] exception-spec
    @endcode

    The qualifiers are only read with `InDeclarator`, or with `IsMember` and not
    after `this`.

    @param first The `(`, or the spaces before it.
    @param last One past the last character.
    @param value Receives the suffix, on success.
    @param options Where the list stands, and whether it is the one of a
    member function.
    @return Success past the suffix, or a failure.

    # Complexity
    Linear in the characters of the suffix, plus the cost of parsing its
    parameter types.
    A default argument with a `<` that has no `>` reads on past its
    parameter, at most to the `)` of the list, so a list that repeats it, as
    in `(int a = i<n, int b = i<n)`, costs the square of its length.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefFunctionSuffix& value,
    ParsedRefFunctionSuffix::Options options = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFFUNCTIONSUFFIX_HPP
