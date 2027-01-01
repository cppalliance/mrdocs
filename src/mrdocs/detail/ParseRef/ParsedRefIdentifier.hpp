//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFIDENTIFIER_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFIDENTIFIER_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <string_view>

namespace mrdocs::detail {

/*  A name, with the white space before it.

    # Example
    Reading ` vector<int>` stores `vector` in `Name`, and `<int>` is left.
*/
struct ParsedRefIdentifier
{
    struct Options
    {
        /* Whether `template` can come before the name. */
        bool AllowDisambiguator = false;
    };

    /* The identifier, without what comes before it. */
    std::string_view Name;
};

/*  Read an identifier.

    # Example
    @code{.cpp}
    ParsedRefIdentifier identifier;
    char const text[] = " vector<int>";
    ParseResult const result = parse(text, text + 12, identifier);
    assert(identifier.Name == "vector");
    assert(result.ptr == text + 7);
    @endcode

    @code{.txt}
    identifier = spaces [ "template" spaces ]
                 nondigit *( nondigit / digit )
    nondigit   = "a"-"z" / "A"-"Z" / "_"
    @endcode

    @param first The next character.
    @param last One past the last character.
    @param value Receives the name, on success.
    @param options What can come before the name.
    @return Success past the name, or a failure where there is none.

    # Complexity
    Linear in the characters read.
*/
ParseResult
parse(
    char const* first,
    char const* last,
    ParsedRefIdentifier& value,
    ParsedRefIdentifier::Options options = {});

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFIDENTIFIER_HPP
