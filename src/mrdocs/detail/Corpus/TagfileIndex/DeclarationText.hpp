//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_DECLARATIONTEXT_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_DECLARATIONTEXT_HPP

// The text of the declarations a tagfile writes, read piece by piece.

#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/detail/ParseRef.hpp>
#include <mrdocs/Metadata.hpp>
#include <string>
#include <string_view>
#include <utility>

namespace mrdocs::detail::tagfile {

/*  Return the type that `text` spells, or nothing if it is not a type.

    It is read as one template argument, which keeps a top-level `const` or
    `volatile`. `"const char*"` is a type, and `"5"` gives nothing.
*/
Optional<Polymorphic<Type>>
parseType(std::string_view text);

/*  Return the qualified name split at its last `::` outside any template argument list, into scope and name.

    The scope is empty for `std`.
*/
std::pair<std::string_view, std::string_view>
splitScope(std::string_view name);

/*  Return the qualified name split at its first `::`, into the outermost name and the rest.

    A `::` in a template argument list does not count:
    `std::chrono::duration` gives `std` and `chrono::duration`.
*/
std::pair<std::string_view, std::string_view>
splitOutermost(std::string_view name);

/*  Return the position of the first `=` outside any bracket, or `npos`.

    # Example
    @code{.cpp}
    std::size_t const pos = topLevelEquals("class T = int");
    assert(pos == 8);
    std::size_t const none = topLevelEquals("class T");
    assert(none == std::string_view::npos);
    std::size_t const guarded = topLevelEquals("A<x == y>");
    assert(guarded == std::string_view::npos);
    @endcode
*/
std::size_t
topLevelEquals(std::string_view text);

/*  Return the last identifier of a declaration, the name of a symbol.

    It is `args` for `Args&&... args`.
*/
std::string_view
lastIdentifier(std::string_view text);

} // mrdocs::detail::tagfile

#endif // MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_DECLARATIONTEXT_HPP
