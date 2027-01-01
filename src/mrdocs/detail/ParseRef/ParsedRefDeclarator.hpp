//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFDECLARATOR_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFDECLARATOR_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/Type.hpp>
#include <utility>
#include "ParsedRefContext.hpp"

namespace mrdocs::detail {

/*  A declarator, which changes the type of the specifiers into the type it declares.

    # Example
    With `Type` holding `long`, reading `(*x)[3]` leaves in it a pointer to an
    array of 3 `long`.
*/
struct ParsedRefDeclarator
{
    /* The type of the specifiers, and the declared type once the rule ran.

       It has to hold a type, which is `auto` when the caller sets none.
    */
    Optional<Polymorphic<mrdocs::Type>> Type =
        Polymorphic<mrdocs::Type>(std::in_place_type<AutoType>);

    /* Whether the declarator, or the one in its parentheses, has a name. */
    bool HasName = false;
};

/*  Read a declarator and apply it to the type of the specifiers.

    Unlike other rules, a failure leaves `value.Type` changed in part.

    # Example
    @code{.cpp}
    ParsedRefDeclarator declarator;
    declarator.Type = Polymorphic<Type>(std::in_place_type<NamedType>);
    (*declarator.Type)->asNamed().Name->Identifier = "long";
    char const text[] = "* x[3]";
    ParseResult const result = parse(text, text + 6, declarator);
    assert(result);
    bool const isArray = (*declarator.Type)->isArray();
    assert(isArray); // an array of 3 `long*`
    @endcode

    @code{.txt}
    declarator = *( spaces ptr-operator ) spaces [ "..." spaces ]
                 [ "(" declarator ")" / identifier ] suffixes
    suffixes   = [ spaces ( array-bounds / function-suffix ) suffixes ]
    @endcode

    The steps for `(**x)(int)` after `long*`:

    1. The operators before the parentheses come first: `long*`.
    2. The suffixes after the parentheses are next: `(int)`, a function that
       returns `long*`.
    3. The declarator in the parentheses is last: `**x`, a pointer to a
       pointer to that function.

    A pointer or a reference to a reference, an array of references or
    functions, and a function that returns an array or a function are
    rejected.

    @param first The next character.
    @param last One past the last character.
    @param value The type, replaced.
    @param context Where the declarator stands.
    @return Success past the declarator, which can be empty, or a failure.

    # Complexity
    O(n * d) for the n characters and the d nested parentheses, since the
    characters in parentheses are read once to find the `)` and once more.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefDeclarator& value,
    ParsedRefContext context = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFDECLARATOR_HPP
