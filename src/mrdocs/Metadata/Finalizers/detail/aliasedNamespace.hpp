//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_ALIASEDNAMESPACE_HPP
#define MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_ALIASEDNAMESPACE_HPP

#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata/Symbol/NamespaceAlias.hpp>

namespace mrdocs::detail {

/*  Return the ID of the namespace that a namespace alias names.

    With `namespace a = lib::v2` and `namespace b = a`, both give the ID of
    `lib::v2`.

    Two source files can declare the same aliases the other way around, and
    in the corpus `a` and `b` can then name each other. The result is the ID
    of one of them.

    @param corpus The corpus with the aliases.
    @param alias The namespace alias.
*/
SymbolID
aliasedNamespace(Corpus const& corpus, NamespaceAliasSymbol const& alias);

} // mrdocs::detail

#endif // MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_ALIASEDNAMESPACE_HPP
