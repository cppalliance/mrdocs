//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "areAliasesOfSame.hpp"
#include "aliasedNamespace.hpp"
#include "replaceAliases.hpp"
#include <mrdocs/Metadata.hpp>

namespace mrdocs::detail {

bool
areAliasesOfSame(Corpus const& corpus, Symbol const& a, Symbol const& b)
{
    if (a.isNamespaceAlias() && b.isNamespaceAlias())
    {
        return aliasedNamespace(corpus, a.asNamespaceAlias()) ==
            aliasedNamespace(corpus, b.asNamespaceAlias());
    }
    MRDOCS_CHECK_OR(a.isTypedef() && b.isTypedef(), false);
    MRDOCS_CHECK_OR(!a.asTypedef().Template && !b.asTypedef().Template, false);
    Polymorphic<Type> aType = a.asTypedef().Type;
    Polymorphic<Type> bType = b.asTypedef().Type;
    replaceAliases(corpus, aType);
    replaceAliases(corpus, bType);
    // Two types can have one text and name different symbols
    return aType == bType && aType->namedSymbol() == bType->namedSymbol();
}

} // mrdocs::detail
