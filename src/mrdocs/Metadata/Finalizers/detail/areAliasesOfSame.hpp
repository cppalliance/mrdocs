//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_AREALIASESOFSAME_HPP
#define MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_AREALIASESOFSAME_HPP

#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata/Symbol.hpp>

namespace mrdocs::detail {

/*  Return true when two symbols are aliases of one type or of one namespace.

    # Example
    @code{.cpp}
    namespace lib {
    inline namespace v2 { using T = int; struct S; }
    using T = int;
    using S = v2::S;
    }
    @endcode

    The result is true for `lib::v2::T` and `lib::T`. It is false for
    `lib::v2::S` and `lib::S`, since the first one is a class.

    Alias templates are not compared, so they give false.

    @param corpus The corpus with the aliases.
    @param a The first symbol.
    @param b The second symbol.
*/
bool
areAliasesOfSame(Corpus const& corpus, Symbol const& a, Symbol const& b);

} // mrdocs::detail

#endif // MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_AREALIASESOFSAME_HPP
