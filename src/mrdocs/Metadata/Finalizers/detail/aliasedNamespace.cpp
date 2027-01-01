//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "aliasedNamespace.hpp"
#include <algorithm>
#include <vector>

namespace mrdocs::detail {

SymbolID
aliasedNamespace(Corpus const& corpus, NamespaceAliasSymbol const& alias)
{
    std::vector<SymbolID> followed{alias.id};
    SymbolID id = alias.AliasedSymbol.id;
    while (Optional<NamespaceAliasSymbol const&> const next =
        corpus.get<NamespaceAliasSymbol>(id))
    {
        MRDOCS_CHECK_OR_BREAK(
            std::ranges::find(followed, id) == followed.end());
        followed.push_back(id);
        id = next->AliasedSymbol.id;
    }
    return id;
}

} // mrdocs::detail
