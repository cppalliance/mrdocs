//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_NAMES_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_NAMES_HPP

// The names a tagfile gives its symbols, read as a reference is.

#include <mrdocs/detail/ParseRef.hpp>
#include <optional>
#include <string_view>

namespace mrdocs::detail::tagfile {

/*  Return the name cut at its first `(`, with trailing blanks removed.

    The `()` of `operator()` is not cut. It recovers the name of a member
    that cppreference writes with its parameter list, as `f(int) const`.
*/
std::string_view
withoutParenthesizedSuffix(std::string_view name);

/*  Return the name parsed as a reference, or nothing.
*/
std::optional<ParsedRef>
parseName(std::string_view name);

/*  Return the declarator of a function parsed as a reference, or nothing.

    Whatever follows the parameter list and its qualifiers is left out. The
    index keeps the list as the tagfile writes it, with `override`, `= 0`
    or `-> int`.
*/
std::optional<ParsedRef>
parseDeclarator(std::string_view declarator);

} // mrdocs::detail::tagfile

#endif // MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_NAMES_HPP
