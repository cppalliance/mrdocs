//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFDECLSPECIFIER_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFDECLSPECIFIER_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/Type.hpp>
#include "ParsedRefContext.hpp"

namespace mrdocs::detail {

/*  One declaration specifier.

    # Example
    Reading `int*` stores the type `int`, and `*` is left. Reading
    `const int` reads `const`, which names no type.
*/
struct ParsedRefDeclSpecifier
{
    struct Options
    {
        /* Whether a specifier before this one already named the type.

           Only `const`, `volatile`, `signed`, `unsigned`, `short` and `long`
           can follow then.
        */
        bool HasType = false;

        /* Where the specifier stands. */
        ParsedRefContext Context = {};
    };

    /* The type the specifier names, if it names one. */
    Optional<Polymorphic<mrdocs::Type>> Type;
};

/*  Read one declaration specifier.

    # Example
    @code{.cpp}
    ParsedRefDeclSpecifier specifier;
    char const text[] = "int*";
    ParseResult const result = parse(text, text + 4, specifier);
    std::string const type = toString(**specifier.Type);
    assert(type == "int");
    assert(result.ptr == text + 3);
    @endcode

    @code{.txt}
    decl-specifier = "const" / "volatile" / "signed" / "unsigned" / "short"
                   / "long" / "char" / "char8_t" / "char16_t" / "char32_t"
                   / "wchar_t" / "bool" / "int" / "float" / "double" / "void"
                   / "auto"
                   / "decltype" spaces "(" spaces "auto" spaces ")"
                   / "decltype" spaces brackets  ; only "(" and ")" count
                   / ( "class" / "struct" / "union" / "typename" / "enum" )
                     spaces type-name
                   / type-name
    @endcode

    @param first The next character.
    @param last One past the last character.
    @param value Receives the type, on success.
    @param options Whether the type is named already, and where it stands.
    @return Success past the specifier, or a failure.

    # Complexity
    Linear in the characters of the specifier, plus the cost of its template
    arguments.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefDeclSpecifier& value,
    ParsedRefDeclSpecifier::Options options = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFDECLSPECIFIER_HPP
