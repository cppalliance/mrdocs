//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "InlineMembersFinalizer.hpp"
#include <llvm/ADT/SmallVector.h>

namespace mrdocs {

namespace {

/*  Append every member list of `src` to the list of the same kind in `dst`.

    It copies, so the ids stay in `src` too. The lists come from the
    description of `NamespaceTranche`, so a list added later is covered.
*/
void
appendMembers(NamespaceTranche& dst, NamespaceTranche const& src)
{
    static constexpr auto lists =
        describe::memberPointers<NamespaceTranche>();
    for (auto const list: lists)
    {
        auto& dstList = dst.*list;
        auto const& srcList = src.*list;
        dstList.insert(dstList.end(), srcList.begin(), srcList.end());
    }
}

} // (anon)

void
InlineMembersFinalizer::
operator()(NamespaceSymbol const& I)
{
    MRDOCS_CHECK_OR(!finalized_.contains(I.id));
    finalized_.emplace(I.id);

    // The members of an inline namespace nested in another one reach the
    // namespace around them through the one that holds it, so a namespace is
    // complete before its members are copied out of it.
    for (SymbolID const& id : I.Members.Namespaces)
    {
        Optional<Symbol const&> sub = corpus_.get(id);
        MRDOCS_CHECK_OR_CONTINUE(sub);
        MRDOCS_CHECK_OR_CONTINUE(sub->isNamespace());
        operator()(sub->asNamespace());
    }

    llvm::SmallVector<SymbolID, 8> inlineNamespaces;
    for (SymbolID const& id : I.Members.Namespaces)
    {
        Optional<Symbol const&> sub = corpus_.get(id);
        MRDOCS_CHECK_OR_CONTINUE(sub);
        MRDOCS_CHECK_OR_CONTINUE(sub->isNamespace());
        MRDOCS_CHECK_OR_CONTINUE(sub->asNamespace().IsInline);
        inlineNamespaces.push_back(id);
    }
    // The lists are collected first because the copy adds members to this
    // namespace, and the inline namespaces copied into it would contribute
    // their members a second time.
    MRDOCS_CHECK_OR(!inlineNamespaces.empty());
    corpus_.modify<NamespaceSymbol>(I.id, [&](NamespaceSymbol& N) {
        for (SymbolID const& id : inlineNamespaces)
        {
            Optional<Symbol const&> sub = corpus_.get(id);
            MRDOCS_CHECK_OR_CONTINUE(sub);
            appendMembers(N.Members, sub->asNamespace().Members);
        }
    });
}

} // mrdocs
