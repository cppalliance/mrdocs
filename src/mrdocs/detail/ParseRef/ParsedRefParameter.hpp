//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFPARAMETER_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFPARAMETER_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/Type.hpp>
#include "ParsedRefContext.hpp"

namespace mrdocs::detail {

/*  One parameter of a parameter list.

    # Example
    Reading `int x = 0` stores the type `int`. Reading `...` sets
    `IsVariadic`, and reading `void` sets `IsVoid`.

    The types of the parameters are adjusted as C++ does.
*/
struct ParsedRefParameter
{
    struct Options
    {
        /* Where the list stands. */
        ParsedRefContext Context = {};

        /* Whether the list is the one of a member function, which can start
           with `this`.
        */
        bool IsMember = false;

        /* Whether a parameter with a type comes before this one. */
        bool HasParameters = false;

        /* Whether a `void` comes before this one. */
        bool HasVoid = false;
    };

    /* The type, empty for `void` and `...`. */
    Optional<Polymorphic<mrdocs::Type>> Type;

    /* Whether the parameter is `...`. */
    bool IsVariadic = false;

    /* Whether the parameter is the `void` of an empty list. */
    bool IsVoid = false;

    /* Whether the parameter is written with `this`. */
    bool IsExplicitObject = false;
};

/*  Read one parameter, and the default argument after it.

    # Example
    @code{.cpp}
    ParsedRefParameter parameter;
    char const text[] = "int x[] = {}, int";
    ParseResult const result = parse(text, text + 17, parameter);
    std::string const type = toString(**parameter.Type);
    assert(type == "int*");
    assert(result.ptr == text + 12);
    @endcode

    @code{.txt}
    parameter = spaces ( "void" / "..." / [ "this" spaces ] type-id spaces
                [ default-argument ] ) spaces
    @endcode

    In a template argument, as `box<f(N = 1)>`, no default argument is read:
    the text is an expression instead. `void` has none.

    @param first The next character.
    @param last One past the last character.
    @param value Receives the parameter, on success.
    @param options Where the list stands, and what comes before.
    @return Success past the parameter, or a failure.

    # Complexity
    Linear in the characters of the parameter, plus the cost of parsing its
    type.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefParameter& value,
    ParsedRefParameter::Options options = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFPARAMETER_HPP
