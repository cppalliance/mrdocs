//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "NamespacesFinalizer.hpp"
#include <mrdocs/Support/Reporter.hpp>
#include <llvm/ADT/SmallVector.h>

namespace mrdocs {

NamespacesFinalizer::FinalizerResult
NamespacesFinalizer::
operator()(NamespaceSymbol const& namespaceSymbol)
{
    reporter_.trace(
        "Finalizing namespace '{}'",
        corpus_.Corpus::qualifiedName(namespaceSymbol));

    // 1) Finalize sub-namespaces
    SymbolID const id = namespaceSymbol.id;
    std::vector<SymbolID> const subNamespaceIds =
        namespaceSymbol.Members.Namespaces;
    llvm::SmallVector<SymbolID, 64> removedNamespaces;
    for (Symbol const& info: corpus_.find(subNamespaceIds))
    {
        MRDOCS_ASSERT(info.isNamespace());
        SymbolID memberID = info.id;
        auto const& member = info.asNamespace();
        if (auto const res = (*this)(member);
            res == FinalizerResult::Removed)
        {
            removedNamespaces.push_back(memberID);
        }
    }
    if (!removedNamespaces.empty())
    {
        corpus_.modify<NamespaceSymbol>(id, [&](NamespaceSymbol& N) {
            for (SymbolID const& memberID : removedNamespaces)
            {
                auto it = std::ranges::find(N.Members.Namespaces, memberID);
                MRDOCS_ASSERT(it != N.Members.Namespaces.end());
                N.Members.Namespaces.erase(it);
            }
        });
    }
    NamespaceSymbol const& I = *corpus_.get<NamespaceSymbol>(id);

    // No more steps for the global namespace
    MRDOCS_CHECK_OR(I.id != SymbolID::global, FinalizerResult::None);

    // 2) Inline namespaces are transparent: their members are already
    // reparented to the enclosing namespace, so the inline namespace itself
    // must not surface as a separate entity. Remove it even when it happens to
    // carry documentation (e.g. an ABI-versioning namespace like `fmt::v12`).
    if (I.IsInline)
    {
        corpus_.extract(id);
        return FinalizerResult::Removed;
    }

    // No more steps for documented namespaces
    MRDOCS_CHECK_OR(!I.doc, FinalizerResult::None);

    // 3) Remove empty undocumented namespaces
    auto memberIds = allMembers(I);
    if (std::ranges::empty(memberIds))
    {
        if (!config_.extractEmptyNamespaces)
        {
            corpus_.extract(id);
            return FinalizerResult::Removed;
        }
        return FinalizerResult::None;
    }

    // 4) If the namespace is regular and undocumented,
    // it's extraction mode is updated according to
    // its members
    MRDOCS_CHECK_OR(I.Extraction == ExtractionMode::Regular, FinalizerResult::None);
    auto members = corpus_.find(memberIds);
    bool allDependencies = true;
    bool allImplementationDefined = true;
    bool anySeeBelow = false;
    for (Symbol const& member : members)
    {
        if (member.Extraction == ExtractionMode::Regular)
        {
            // It has a regular member, so it should remain
            // regular
            return FinalizerResult::None;
        }
        if (member.Extraction != ExtractionMode::Dependency)
        {
            allDependencies = false;
        }
        if (member.Extraction != ExtractionMode::ImplementationDefined)
        {
            allImplementationDefined = false;
        }
        if (member.Extraction == ExtractionMode::SeeBelow)
        {
            anySeeBelow = true;
        }
    }

    ExtractionMode extraction = I.Extraction;
    if (allDependencies)
    {
        extraction = ExtractionMode::Dependency;
    }
    else if (allImplementationDefined)
    {
        extraction = ExtractionMode::ImplementationDefined;
    }
    else if (anySeeBelow)
    {
        extraction = ExtractionMode::SeeBelow;
    }
    corpus_.modify<NamespaceSymbol>(id, [&](NamespaceSymbol& N) {
        N.Extraction = extraction;
    });
    return FinalizerResult::Changed;
}

} // mrdocs
