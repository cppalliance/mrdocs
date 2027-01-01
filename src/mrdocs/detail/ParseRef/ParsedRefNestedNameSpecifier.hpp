//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFNESTEDNAMESPECIFIER_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFNESTEDNAMESPECIFIER_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/Name.hpp>

namespace mrdocs::detail {

/*  The scopes before a name, each with its `::`.

    # Example
    The `lib::box<int>::` of `long lib::box<int>::* x`.
*/
struct ParsedRefNestedNameSpecifier
{
    struct Options
    {
        /* Whether to store the template arguments of the scopes. A caller
           that only needs where the specifier ends does not.
        */
        bool ReadTemplateArguments = true;
    };

    /* The name of the last scope, whose prefix is the scope before it. */
    Optional<Polymorphic<Name>> Scope = std::nullopt;
};

/*  Read a nested name specifier.

    @code{.txt}
    nested-name-specifier = [ "::" ] 1*( [ "template" spaces ] identifier
                            [ spaces template-args ] spaces "::" spaces )
    @endcode
    A template argument list is read only when a `::` follows its `>`, so
    the `a < b` of a comparison costs one pass over its brackets.

    @param first The next character.
    @param last One past the last character.
    @param value Receives the name of the scopes, on success.
    @param options What to read of each scope.
    @return Success past the last `::`, or a mismatch.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefNestedNameSpecifier& value,
    ParsedRefNestedNameSpecifier::Options options = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFNESTEDNAMESPECIFIER_HPP
